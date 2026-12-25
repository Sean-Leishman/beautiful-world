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
    : Light(position, intensity), normal(normal), size(size)
{
  Vec3 axis = (fabs(normal.y) < 0.9999) ? Vec3(0.0f, 1.0f, 0.0f)
                                        : Vec3(1.0f, 0.0f, 0.0f);

  u = Vec3::normalize(normal.cross(axis));
  v = normal.cross(u);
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

float AreaLight::radius() const
{
  return std::max({size.x, size.y, size.z, 0.3});
}

double AreaLight::cos_max(const Vec3& point) const
{
  Vec3 to_center = position - point;
  double dist2 = to_center.dot(to_center);
  double radius2 = radius() * radius();
  // From outside, only the cone the sphere fills can reach it.
  return dist2 > radius2 ? std::sqrt(1 - radius2 / dist2) : -1;
}

float AreaLight::chance(const Vec3& point) const
{
  return 1 / (2 * M_PI * (1 - cos_max(point)));
}

Vec3 AreaLight::sample(const Vec3& point, Vec3& direction,
                       float& distance) const
{
  Vec3 to_center = position - point;
  double dist2 = to_center.dot(to_center);
  double radius2 = radius() * radius();
  bool outside = dist2 > radius2;

  double cone = 1 - cos_max(point);
  double cos_theta = 1 - random_double() * cone;
  double sin_theta = std::sqrt(std::max(0.0, 1 - cos_theta * cos_theta));
  double phi = 2 * M_PI * random_double();

  Vec3 forward = Vec3::normalize(to_center);
  Vec3 axis = (fabs(forward.y) < 0.9999) ? Vec3(0.0f, 1.0f, 0.0f)
                                         : Vec3(1.0f, 0.0f, 0.0f);
  Vec3 tangent = Vec3::normalize(forward.cross(axis));
  Vec3 bitangent = forward.cross(tangent);
  direction = tangent * (std::cos(phi) * sin_theta) +
              bitangent * (std::sin(phi) * sin_theta) + forward * cos_theta;

  double half_chord =
      std::sqrt(std::max(0.0, radius2 - dist2 * sin_theta * sin_theta));
  distance =
      std::sqrt(dist2) * cos_theta + (outside ? -half_chord : half_chord);
  return intensity * (2 * cone);
}

void AreaLight::transform(Mat4& view_matrix)
{
  Vec3 translate = view_matrix.translate();
  position = position + translate;
}
