#include "light.hpp"
#include "vector.hpp"

#include <algorithm>

Light::Light(Vec3 position, Vec3 intensity, PPMColor color)
    : position(position), intensity(intensity), color(color) {};
Light::Light(Vec3 position, Vec3 intensity)
    : position(position), intensity(intensity), color(PPMColor(254, 255, 255))
{
}

Vec3 Light::sample(const Vec3& point, Vec3& direction, float& distance) const
{
  Vec3 to_light = position - point;
  distance = to_light.length();
  direction = to_light / distance;
  return intensity;
}

PointLight::PointLight(Vec3 position, Vec3 intensity)
    : Light(position, intensity) {};
float PointLight::compute_intensity(float NdotL)
{
  return std::max(std::min(NdotL, 1.0f), 0.0f);
}
Vec3 PointLight::get_position() { return position; }

void PointLight::transform(Mat4& view_matrix)
{
  Vec3 translate = view_matrix.translate();
  position = position + translate;
}

AmbientLight::AmbientLight(Vec3 intensity, PPMColor color)
    : Light(Vec3(), intensity, color)
{
}
float AmbientLight::compute_intensity(float) { return 0; };
Vec3 AmbientLight::get_position() { return position; }

void AmbientLight::transform(Mat4&) { return; }

AreaLight::AreaLight(Vec3 position, Vec3 intensity, Vec3 normal, Vec3 size)
    : Light(position, intensity), normal(Vec3::normalize(normal)), size(size)
{
  // Facing up or down, `size` is along x and z. Otherwise its second part is
  // the height.
  Vec3 axis = (fabs(this->normal.y) < 0.9999) ? Vec3(0.0f, 1.0f, 0.0f)
                                              : Vec3(0.0f, 0.0f, 1.0f);

  u = Vec3::normalize(this->normal.cross(axis));
  v = this->normal.cross(u);
}

float AreaLight::compute_intensity(float) { return 0; }
Vec3 AreaLight::get_position()
{
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_real_distribution<> dis(-0.5, 0.5);
  float random_u = dis(gen) * size.x;
  float random_v = dis(gen) * size.y;
  return position + (u * random_u) + (v * random_v);
}

Vec3 AreaLight::at(float s, float t) const
{
  return position + u * (s * size.x) + v * (t * size.y);
}

float AreaLight::solid_angle(const Vec3& direction, float distance) const
{
  // Both faces shine.
  return fabs(normal.dot(direction)) * size.x * size.y / (distance * distance);
}

Vec3 AreaLight::sample(const Vec3& point, Vec3& direction,
                       float& distance) const
{
  Vec3 to_light =
      at(random_double(-0.5, 0.5), random_double(-0.5, 0.5)) - point;
  distance = to_light.length();
  direction = to_light / distance;
  return intensity * (solid_angle(direction, distance) / M_PI);
}

void AreaLight::transform(Mat4& view_matrix)
{
  Vec3 translate = view_matrix.translate();
  position = position + translate;
}
