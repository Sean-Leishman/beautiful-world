#include "shape.hpp"
#include "intersection.hpp"
#include "material.hpp"
#include "ray.hpp"
#include "vector.hpp"

#include <cmath>
#include <utility>

#define EPSILON 0.00000001f

Shape::Shape() {};
Shape::Shape(std::shared_ptr<Material> material)
    : material(std::move(material)) {};

Sphere::Sphere(Vec3 center, float radius, std::unique_ptr<Material> material)
    : center(center), radius(radius), Shape(std::move(material))
{
  bbox = {center - radius, center + radius};
};

std::ostream& operator<<(std::ostream& os, const Shape& shape)
{
  os << "Area: " << shape.name();
  return os;
}

bool Sphere::intersect(const Ray& ray, float tmin, float tmax,
                       Intersection* intersection) const
{
  Vec3 oc = ray.origin - center;
  float a = ray.direction.dot(ray.direction);
  float b = oc.dot(ray.direction);
  float c = oc.dot(oc) - radius * radius;
  float discriminant = b * b - a * c;

  if (discriminant < 0)
    return false;

  float sqrt_disc = std::sqrt(discriminant);
  float temp = (-b - sqrt_disc) / a;
  if (temp < tmax && temp > tmin)
  {
    intersection->distance = temp;
    intersection->position = ray.point_at_parameter(temp);
    intersection->normal =
        (intersection->position - center) / radius; // Already unit length
    intersection->object = get_shared_ptr();
    return true;
  }
  temp = (-b + sqrt_disc) / a;
  if (temp < tmax && temp > tmin)
  {
    intersection->distance = temp;
    intersection->position = ray.point_at_parameter(temp);
    intersection->normal =
        (intersection->position - center) / radius; // Already unit length
    intersection->object = get_shared_ptr();
    return true;
  }
  return false;
}

Vec2 Sphere::interpolate_uv(const Intersection* hit_info) const
{
  Vec3 point = hit_info->position;
  point = point - center;
  point = point * -1;

  float theta = atan2(point.z, point.x);
  float phi = asin(point.y / radius);

  float u = (theta) / (2 * M_PI) + 0.5f;
  float v = phi / (M_PI) + 0.5;

  return {u, v};
}

void Sphere::transform(Mat4& view_matrix)
{
  center = center + view_matrix.translate();
}

MovingShape::MovingShape(std::shared_ptr<Shape> shape, const Vec3& motion)
    : Shape(shape->material), shape(shape), motion(motion)
{
  bbox = shape->bbox;
  bbox.expand_for({shape->bbox.min + motion, shape->bbox.max + motion});
}

bool MovingShape::intersect(const Ray& ray, float tmin, float tmax,
                            Intersection* intersection) const
{
  // Moving the ray back is the same as moving the shape on.
  Ray moved = ray;
  moved.origin = ray.origin - motion * ray.time;
  if (!shape->intersect(moved, tmin, tmax, intersection))
    return false;

  intersection->position = intersection->position + motion * ray.time;
  intersection->time = ray.time;
  intersection->object = get_shared_ptr();
  return true;
}

Vec2 MovingShape::interpolate_uv(const Intersection* hit_info) const
{
  Intersection at_start = *hit_info;
  at_start.position = hit_info->position - motion * hit_info->time;
  return shape->interpolate_uv(&at_start);
}

Cylinder::Cylinder(Vec3 center, Vec3 axis, float radius, float height,
                   std::unique_ptr<Material> material)
    : Shape(std::move(material)), center(center), axis(Vec3::normalize(axis)),
      radius(radius), height(height)
{
  // How far the round part and the two ends reach along x, y and z.
  auto reach = [&](double along)
  { return height * std::abs(along) + radius * std::sqrt(1 - along * along); };
  const Vec3& unit = this->axis;
  Vec3 size(reach(unit.x), reach(unit.y), reach(unit.z));
  bbox = {center - size, center + size};
};

// The ray is inside while it is both within the round tube and between the two
// flat ends, so it goes in at the later start and out at the earlier end.
bool Cylinder::intersect(const Ray& ray, float tmin, float tmax,
                         Intersection* intersection) const
{
  constexpr double FAR = std::numeric_limits<float>::max();
  Vec3 from = ray.origin - center;
  double from_along = from.dot(axis);
  double direction_along = ray.direction.dot(axis);
  Vec3 from_side = from - axis * from_along;
  Vec3 direction_side = ray.direction - axis * direction_along;

  double tube_in = -FAR, tube_out = FAR;
  double a = direction_side.dot(direction_side);
  double b = direction_side.dot(from_side);
  double c = from_side.dot(from_side) - radius * radius;
  if (a > EPSILON)
  {
    double discriminant = b * b - a * c;
    if (discriminant < 0)
      return false;
    tube_in = (-b - std::sqrt(discriminant)) / a;
    tube_out = (-b + std::sqrt(discriminant)) / a;
  }
  else if (c > 0)
    return false; // runs alongside

  double ends_in = -FAR, ends_out = FAR;
  if (std::abs(direction_along) > EPSILON)
  {
    double near = -std::copysign(height, direction_along);
    ends_in = (near - from_along) / direction_along;
    ends_out = (-near - from_along) / direction_along;
  }
  else if (std::abs(from_along) > height)
    return false; // passes over an end

  double in = std::max(tube_in, ends_in);
  double out = std::min(tube_out, ends_out);
  if (in > out)
    return false;

  bool from_outside = in > tmin;
  double t = from_outside ? in : out;
  if (t <= tmin || t >= tmax)
    return false;

  bool on_tube = from_outside ? tube_in > ends_in : tube_out < ends_out;
  double along = from_along + direction_along * t;
  intersection->distance = t;
  intersection->position = ray.point_at_parameter(t);
  intersection->normal = on_tube ? (from_side + direction_side * t) / radius
                                 : axis * std::copysign(1.0, along);
  intersection->object = get_shared_ptr();
  return true;
}

Vec2 Cylinder::interpolate_uv(const Intersection* hit_info) const
{
  Quaternion rotation = rotation_from_to(axis, Vec3(0.0f, 1.0f, 0.0f));
  Vec3 point = rotate_vector(hit_info->position - center, rotation);
  point = point * -1;

  float theta = atan2(point.z, point.x);
  float u = theta / (2 * M_PI) + 0.5f;
  float v = 0.5f + point.y / (2 * height);

  return {u, v};
}

void Cylinder::transform(Mat4& view_matrix)
{
  Vec3 new_axis = view_matrix * axis;
  axis = new_axis;

  center = center + view_matrix.translate();
}

Triangle::Triangle()
    : v0(Vec3()), v1(Vec3()), v2(Vec3()), Shape(std::unique_ptr<Material>())
{
  uv0 = get_uv(v0);
  uv1 = get_uv(v1);
  uv2 = get_uv(v2);
}

Triangle::Triangle(Vec3 v0, Vec3 v1, Vec3 v2,
                   std::shared_ptr<Material> material)
    : v0(v0), v1(v1), v2(v2), Shape(std::move(material))
{
  uv0 = get_uv(v0);
  uv1 = get_uv(v1);
  uv2 = get_uv(v2);

  bbox = {Vec3{std::min({v0.x, v1.x, v2.x}), std::min({v0.y, v1.y, v2.y}),
               std::min({v0.z, v1.z, v2.z})},
          Vec3{std::max({v0.x, v1.x, v2.x}), std::max({v0.y, v1.y, v2.y}),
               std::max({v0.z, v1.z, v2.z})}};
};

void Triangle::set_normals(const Vec3& at_v0, const Vec3& at_v1,
                           const Vec3& at_v2)
{
  has_normals = true;
  n0 = at_v0;
  n1 = at_v1;
  n2 = at_v2;
}

bool Triangle::intersect(const Ray& ray, float tmin, float tmax,
                         Intersection* intersection) const
{
  Vec3 edge1 = v1 - v0;
  Vec3 edge2 = v2 - v0;

  Vec3 h = ray.direction.cross(edge2);
  float a = edge1.dot(h);

  if (a > -EPSILON && a < EPSILON)
    return false;

  float f = 1.0 / a;
  Vec3 s = ray.origin - v0;
  float u = f * s.dot(h);

  if (u < 0.0 || u > 1.0)
    return false;

  Vec3 q = s.cross(edge1);
  float v = f * ray.direction.dot(q);

  if (v < 0.0 || u + v > 1.0)
    return false;

  float t = f * edge2.dot(q);
  if (t > tmin && t < tmax)
  {
    intersection->position = ray.point_at_parameter(t);
    intersection->distance = t;
    intersection->normal = Vec3::normalize(edge1.cross(edge2));
    if (intersection->normal.dot(ray.direction) > 0)
    {
      intersection->normal = intersection->normal * -1;
    }
    if (has_normals)
    {
      Vec3 smooth = Vec3::normalize(n0 * (1 - u - v) + n1 * u + n2 * v);
      intersection->inside = smooth.dot(intersection->normal) < 0;
      if (intersection->inside)
        smooth = smooth * -1;
      // Near the outline a smooth normal can face away from the ray. The flat
      // one never does.
      if (smooth.dot(ray.direction) < 0)
        intersection->normal = smooth;
    }
    intersection->object = get_shared_ptr();
    return true;
  }

  return false;
}

Vec2 Triangle::get_uv(const Vec3& point) const
{
  float min_x = std::min({v0.x, v1.x, v2.x});
  float max_x = std::max({v0.x, v1.x, v2.x});
  float min_z = std::min({v0.z, v1.z, v2.z});
  float max_z = std::max({v0.z, v1.z, v2.z});

  float u = (point.x - min_x) / (max_x - min_x);
  float v = (point.z - min_z) / (max_z - min_z);

  return {u, v};
}

Vec2 Triangle::interpolate_uv(const Intersection* hit_info) const
{
  Vec3 point = hit_info->position;

  Vec3 e0 = v2 - v0;
  Vec3 e1 = v1 - v0;
  Vec3 e2 = point - v0;

  float d00 = e0.dot(e0);
  float d01 = e0.dot(e1);
  float d11 = e1.dot(e1);
  float d20 = e2.dot(e0);
  float d21 = e2.dot(e1);
  float denom = d00 * d11 - d01 * d01;

  Vec3 barycentric;
  barycentric.z = (d11 * d20 - d01 * d21) / denom;
  barycentric.y = (d00 * d21 - d01 * d20) / denom;
  barycentric.x = 1 - barycentric.y - barycentric.z;

  float u =
      uv0.u * barycentric.x + uv1.u * barycentric.y + uv2.u * barycentric.z;

  float v =
      uv0.v * barycentric.x + uv1.v * barycentric.y + uv2.v * barycentric.z;

  return {u, v};
}

void Triangle::transform(Mat4& view_matrix)
{
  v0 = view_matrix * v0;
  v1 = view_matrix * v1;
  v2 = view_matrix * v2;

  Vec3 translate = view_matrix.translate();
  v0 = v0 + translate;
  v1 = v1 + translate;
  v2 = v2 + translate;
}
