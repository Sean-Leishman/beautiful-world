#pragma once

#include "intersection.hpp"
#include "material.hpp"
#include "ray.hpp"
#include "shape.hpp"
#include "vector.hpp"

#include <limits>

struct Vec2
{
  float u;
  float v;

  Vec2 operator*(const float& f) const { return Vec2{u * f, v * f}; }
  Vec2 operator+(const Vec2& f) const { return Vec2{u + f.u, v + f.v}; }
  friend std::ostream& operator<<(std::ostream& out, const Vec2& v)
  {
    out << "(" << v.u << "," << v.v << ")";
    return out;
  }
};

class Intersection;

// Holds nothing until it is expanded.
struct BoundingBox
{
  static constexpr float FAR = std::numeric_limits<float>::max();
  Vec3 min{FAR, FAR, FAR};
  Vec3 max{-FAR, -FAR, -FAR};

  static constexpr float EPSILON = 1e-8f;

  // How far along the ray it goes in and comes out. It misses if `leave` is
  // less than `enter`. `inverse` is 1 / ray.direction, worked out once for the
  // whole tree.
  void crossing(const Ray& ray, const Vec3& inverse, float& enter,
                float& leave) const
  {
    Vec3 t0 = (min - ray.origin) * inverse;
    Vec3 t1 = (max - ray.origin) * inverse;

    Vec3 tminv = t0.min(t1);
    Vec3 tmaxv = t0.max(t1);

    enter = std::max({tminv.x, tminv.y, tminv.z});
    leave = std::min({tmaxv.x, tmaxv.y, tmaxv.z});
  }

  bool intersect(const Ray& ray, const Vec3& inverse) const
  {
    float enter, leave;
    crossing(ray, inverse, enter, leave);

    // Skip boxes behind the ray and those past the closest hit so far.
    return leave >= std::max(enter, 0.0f) && enter <= ray.hit_distance;
  }
  Vec3 centroid()
  {
    return {
        (min.x + max.x) / 2,
        (min.y + max.y) / 2,
        (min.z + max.z) / 2,
    };
  }

  float surface() const
  {
    Vec3 size = max - min;
    return 2 * (size.x * size.y + size.y * size.z + size.z * size.x);
  }

  void expand_for(const BoundingBox& b)
  {
    min.x = std::min(min.x, b.min.x);
    min.y = std::min(min.y, b.min.y);
    min.z = std::min(min.z, b.min.z);
    max.x = std::max(max.x, b.max.x);
    max.y = std::max(max.y, b.max.y);
    max.z = std::max(max.z, b.max.z);
  }
};

class Shape : public std::enable_shared_from_this<Shape>
{
  private:
  public:
  std::shared_ptr<Material> material;
  BoundingBox bbox;

  Shape();
  Shape(std::shared_ptr<Material> material);
  virtual ~Shape() = default;

  virtual std::shared_ptr<const Shape> get_shared_ptr() const = 0;
  virtual bool intersect(const Ray& ray, float tmin, float tmax,
                         Intersection* intersection) const = 0;
  virtual Vec2 interpolate_uv(const Intersection* hit_info) const = 0;
  virtual std::string name() const = 0;
  friend std::ostream& operator<<(std::ostream& os, const Shape& shape);

  virtual void transform(Mat4& view_matrix) = 0;
};

class Sphere : public Shape
{
  private:
  Vec3 center;
  double radius;

  public:
  Sphere(Vec3, float, std::unique_ptr<Material>);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }
  Vec2 interpolate_uv(const Intersection* hit_info) const override;
  bool intersect(const Ray&, float, float, Intersection*) const override;
  std::string name() const override { return "Sphere"; };
  void transform(Mat4& view_matrix) override;
};

// Another shape, sliding by `motion` while the camera is open.
class MovingShape : public Shape
{
  private:
  std::shared_ptr<Shape> shape;
  Vec3 motion;

  public:
  MovingShape(std::shared_ptr<Shape> shape, const Vec3& motion);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }
  Vec2 interpolate_uv(const Intersection* hit_info) const override;
  bool intersect(const Ray& ray, float tmin, float tmax,
                 Intersection* intersection) const override;
  std::string name() const override { return "Moving " + shape->name(); };
  void transform(Mat4& view_matrix) override { shape->transform(view_matrix); }
};

class Cylinder : public Shape
{
  private:
  Vec3 center;
  Vec3 axis;
  float radius;
  float height;

  public:
  Cylinder(Vec3, Vec3, float, float, std::unique_ptr<Material>);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }

  Vec2 interpolate_uv(const Intersection* hit_info) const override;
  bool intersect(const Ray& ray, float tmin, float tmax,
                 Intersection* intersection) const override;
  std::string name() const override { return "Cylinder"; };
  void transform(Mat4& view_matrix) override;
};

class Triangle : public Shape
{
  private:
  Vec3 v0;
  Vec3 v1;
  Vec3 v2;

  Vec2 uv0;
  Vec2 uv1;
  Vec2 uv2;

  // Outward normals at the corners, for triangles that belong to a model.
  bool has_normals = false;
  Vec3 n0;
  Vec3 n1;
  Vec3 n2;

  public:
  Triangle();
  Triangle(Vec3, Vec3, Vec3, std::shared_ptr<Material>);
  void set_normals(const Vec3& at_v0, const Vec3& at_v1, const Vec3& at_v2);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }

  Vec2 get_uv(const Vec3& point) const;
  bool intersect(const Ray& ray, float tmin, float tmax,
                 Intersection* intersection) const override;
  Vec2 interpolate_uv(const Intersection* hit_info) const override;
  std::string name() const override { return "Triangle"; };
  void transform(Mat4& view_matrix) override;
};
