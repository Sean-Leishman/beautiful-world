// A black ball slides across a white background and is in the way for a quarter
// of the time. That spot should look a quarter darker, whether it is seen
// directly, in a mirror or by the shadow it casts.

#include "raytracer.hpp"
#include "scene.hpp"

#include <cmath>
#include <iostream>

static void add_ball(Scene& scene, const Vec3& position)
{
  auto black = std::make_unique<DiffuseMaterial>();
  black->diffuse_color = PPMColor(0.0f, 0.0f, 0.0f);
  auto ball = std::make_shared<Sphere>(position, 0.5f, std::move(black));
  scene.add_shape(std::make_shared<MovingShape>(ball, Vec3(2.0f, 0.0f, 0.0f)));
}

static void add_floor(Scene& scene, std::unique_ptr<Material> material)
{
  scene.add_shape(std::make_shared<Triangle>(
      Vec3(-50.0f, 0.0f, -50.0f), Vec3(50.0f, 0.0f, -50.0f),
      Vec3(0.0f, 0.0f, 50.0f), std::move(material)));
}

// Looks from `from` towards the origin.
static bool check(const std::string& name, Scene& scene, const Vec3& from,
                  float expected)
{
  scene.build_bvh();
  PRenderHole camera(1001, 1001, from, Vec3(), Vec3(0.0f, 1.0f, 0.0f), 1.0f,
                     0.0f, 0.0f, 1.0f);
  camera.defocus = true;
  Pathtracer pathtracer(&scene, &camera, 5, 1);

  constexpr int samples = 100000;
  double total = 0;
  for (int i = 0; i < samples; ++i)
  {
    Ray ray = camera.compute_ray(500, 500);
    total += pathtracer.trace_ray(ray, 0).x;
  }
  float seen = total / samples;
  bool ok = std::abs(seen - expected) < 0.01f;
  std::cout << (ok ? "ok    " : "FAIL  ") << name << ": " << seen
            << ", expected " << expected << "\n";
  return ok;
}

int main()
{
  Vec3 white(1.0f, 1.0f, 1.0f);

  Scene direct;
  direct.bg_color = PPMColor(white);
  add_ball(direct, Vec3());
  bool ok = check("direct", direct, Vec3(0.0f, 0.0f, 6.0f), 0.75f);

  Scene mirrored;
  mirrored.bg_color = PPMColor(white);
  auto mirror = std::make_unique<ReflectiveMaterial>();
  mirror->is_reflective = true;
  mirror->reflectivity = 1;
  mirror->specular_color = PPMColor(white);
  add_floor(mirrored, std::move(mirror));
  add_ball(mirrored, Vec3(0.0f, 3.0f, -3.0f));
  ok &= check("mirror", mirrored, Vec3(0.0f, 3.0f, 3.0f), 0.75f);

  Scene shadowed;
  shadowed.bg_color = PPMColor(0.0f, 0.0f, 0.0f);
  auto matte = std::make_unique<DiffuseMaterial>();
  matte->diffuse_color = PPMColor(white);
  add_floor(shadowed, std::move(matte));
  add_ball(shadowed, Vec3(0.0f, 3.0f, 0.0f));
  shadowed.lights.push_back(
      std::make_shared<PointLight>(Vec3(0.0f, 10.0f, 0.0f), white));
  ok &= check("shadow", shadowed, Vec3(0.0f, 3.0f, 6.0f), 0.75f);
  return ok ? 0 : 1;
}
