// A white surface surrounded by even light sends on all it receives, so it
// should look exactly as bright as the light.

#include "material.hpp"
#include "raytracer.hpp"
#include "scene.hpp"
#include "shape.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <utility>

// The even light comes from the background, or from a lamp around the scene,
// which the path tracer samples directly.
static float brightness(std::unique_ptr<Material> material, float cos_view,
                        bool lamp)
{
  material->diffuse_color = PPMColor(1.0f, 1.0f, 1.0f);

  Scene scene;
  if (lamp)
  {
    Vec3 white(1.0f, 1.0f, 1.0f);
    Vec3 size(10.0f, 10.0f, 0.0f);
    AreaLight light(Vec3(), white, Vec3(0.0f, -1.0f, 0.0f), size);
    scene.lights.push_back(std::make_shared<AreaLight>(light));
    scene.add_shape(std::make_shared<Sphere>(
        Vec3(), light.radius(),
        std::make_unique<EmissiveMaterial>(DiffuseMaterial(), light)));
  }
  else
  {
    scene.bg_color = PPMColor(1.0f, 1.0f, 1.0f);
  }
  scene.add_shape(std::make_shared<Sphere>(Vec3(), 1.0f, std::move(material)));
  scene.build_bvh();

  PRenderHole camera;
  Pathtracer pathtracer(&scene, &camera, 50, 1);

  constexpr int samples = 100000;
  float offset = std::sqrt(1 - cos_view * cos_view);
  double total = 0;
  for (int i = 0; i < samples; ++i)
  {
    Ray ray{Vec3(offset, 0.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f)};
    total += pathtracer.trace_ray(ray, 0).x;
  }
  return total / samples;
}

static bool check(const std::string& name, float value, float lowest)
{
  constexpr float noise = 0.02f;
  bool ok = value > lowest - noise && value < 1 + noise;
  std::cout << (ok ? "ok    " : "FAIL  ") << name << ": " << value << "\n";
  return ok;
}

int main()
{
  bool ok = true;
  for (bool lamp : {false, true})
  {
    for (float cos_view : {1.0f, 0.7f, 0.3f})
    {
      std::string where = (lamp ? " in a lamp at cos " : " under sky at cos ") +
                          std::to_string(cos_view).substr(0, 3);
      ok &= check(
          "matte" + where,
          brightness(std::make_unique<DiffuseMaterial>(), cos_view, lamp), 1);

      auto glass = std::make_unique<RefractiveMaterial>();
      glass->is_refractive = true;
      glass->refractive_index = 1.5f;
      ok &= check("glass" + where, brightness(std::move(glass), cos_view, lamp),
                  1);

      // Light that bounces between the tiny bumps on rough metal is not
      // followed, so rougher metal is allowed to be darker.
      for (auto [reflectivity, lowest] : {std::pair{0.5f, 0.79f},
                                          {0.75f, 0.97f},
                                          {0.9f, 1.0f},
                                          {0.95f, 1.0f}})
      {
        auto metal = std::make_unique<ReflectiveMaterial>();
        metal->is_reflective = true;
        metal->reflectivity = reflectivity;
        ok &=
            check("metal " + std::to_string(reflectivity).substr(0, 4) + where,
                  brightness(std::move(metal), cos_view, lamp), lowest);
      }
    }
  }
  return ok ? 0 : 1;
}
