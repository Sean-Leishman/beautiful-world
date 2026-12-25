// Rays aimed into a cylinder hit its surface where they first reach it, with
// the normal pointing outwards, however it is moved or tilted.

#include "random.h"
#include "scene.hpp"

#include <cmath>
#include <iostream>

static bool check(const Vec3& center, const Vec3& axis)
{
  constexpr float radius = 0.6f, half_height = 1.1f;
  Vec3 unit = Vec3::normalize(axis);
  auto inside = [&](const Vec3& point)
  {
    Vec3 from = point - center;
    double along = from.dot(unit);
    return std::abs(along) <= half_height &&
           (from - unit * along).length() <= radius;
  };

  Scene scene;
  scene.add_shape(std::make_shared<Cylinder>(
      center, axis, radius, half_height, std::make_unique<DiffuseMaterial>()));
  scene.build_bvh();

  int wrong = 0;
  for (int i = 0; i < 5000; ++i)
  {
    Vec3 target;
    do
      target = center + random_in_unit_sphere() * 1.3f;
    while (!inside(target));
    Vec3 origin = center + random_unit_vector() * 4.0f;
    Ray ray{origin, Vec3::normalize(target - origin)};

    Intersection hit;
    bool ok = scene.intersect_bvh(ray, hit) &&
              inside(hit.position - hit.normal * 0.001f) &&
              !inside(hit.position + hit.normal * 0.001f) &&
              std::abs(hit.normal.length() - 1) < 0.001f;
    for (float t = 0; ok && t < hit.distance - 0.01f; t += 0.02f)
      ok = !inside(ray.point_at_parameter(t));
    wrong += !ok;
  }
  std::cout << (wrong ? "FAIL" : "ok") << ": " << wrong
            << " of 5000 rays wrong, center " << center << " axis " << axis
            << "\n";
  return wrong == 0;
}

int main()
{
  Vec3 moved(3.0f, 2.0f, -1.0f);
  bool ok = check(Vec3(), Vec3(0.0f, 1.0f, 0.0f));
  ok &= check(moved, Vec3(0.0f, 1.0f, 0.0f));
  ok &= check(moved, Vec3(1.0f, 0.0f, 0.0f));
  ok &= check(moved, Vec3(1.0f, 2.0f, -0.5f));
  return ok ? 0 : 1;
}
