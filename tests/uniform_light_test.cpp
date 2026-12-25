// A white surface surrounded by even light sends on all it receives, so it
// should look exactly as bright as the light. A coloured one should look its
// own colour.

#include "cloud.hpp"
#include "material.hpp"
#include "raytracer.hpp"
#include "scene.hpp"
#include "shape.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

// The path tracer samples lamps and a sky picture directly, but not a plain
// background.
enum Lighting
{
  BACKGROUND,
  LAMPS,
  SKY,
};

// `scene` holds something of about radius 1 around the origin.
static Vec3 look(Scene& scene, float cos_view, Lighting lighting)
{
  if (lighting == LAMPS)
  {
    Vec3 white(1.0f, 1.0f, 1.0f);
    Vec3 size(20.0f, 20.0f, 0.0f);
    for (Vec3 side : {Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f),
                      Vec3(0.0f, 0.0f, 1.0f)})
    {
      scene.add_area_light(AreaLight(side * 10.0f, white, side, size));
      scene.add_area_light(AreaLight(side * -10.0f, white, side, size));
    }
  }
  else if (lighting == SKY)
  {
    scene.set_sky(SkyLight(8, 4, std::vector(32, Vec3(1.0f, 1.0f, 1.0f))));
  }
  else
  {
    scene.bg_color = PPMColor(1.0f, 1.0f, 1.0f);
  }
  scene.build_bvh();

  PRenderHole camera;
  Pathtracer pathtracer(&scene, &camera, 50, 1);

  constexpr int samples = 100000;
  float offset = std::sqrt(1 - cos_view * cos_view);
  Vec3 total;
  for (int i = 0; i < samples; ++i)
  {
    Ray ray{Vec3(offset, 0.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f)};
    total = total + pathtracer.trace_ray(ray, 0);
  }
  return total / samples;
}

static Vec3 look(std::unique_ptr<Material> material, const Vec3& color,
                 float cos_view, Lighting lighting)
{
  material->diffuse_color = PPMColor(color);
  material->specular_color = PPMColor(color);

  Scene scene;
  scene.add_shape(std::make_shared<Sphere>(Vec3(), 1.0f, std::move(material)));
  return look(scene, cos_view, lighting);
}

static float brightness(std::unique_ptr<Material> material, float cos_view,
                        Lighting lighting)
{
  Vec3 white(1.0f, 1.0f, 1.0f);
  return look(std::move(material), white, cos_view, lighting).x;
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
  std::vector<Puff> puff{{Vec3(0.013f, 0.017f, 0.011f), 1.0f}};
  auto cloud = std::make_shared<Cloud>(
      puff, 3,
      std::make_shared<CloudMaterial>(PPMColor(1.0f, 1.0f, 1.0f), 0.6f));

  bool ok = true;
  for (auto [lighting, name] :
       {std::pair{BACKGROUND, "background"}, {LAMPS, "lamps"}, {SKY, "sky"}})
  {
    Scene cloudy;
    cloudy.add_shape(cloud);
    ok &=
        check(std::string("cloud in ") + name, look(cloudy, 1, lighting).x, 1);

    for (float cos_view : {1.0f, 0.7f, 0.3f})
    {
      std::string where = std::string(" in ") + name + " at cos " +
                          std::to_string(cos_view).substr(0, 3);
      ok &= check(
          "matte" + where,
          brightness(std::make_unique<DiffuseMaterial>(), cos_view, lighting),
          1);

      auto glass = std::make_unique<RefractiveMaterial>();
      glass->is_refractive = true;
      glass->refractive_index = 1.5f;
      ok &= check("glass" + where,
                  brightness(std::move(glass), cos_view, lighting), 1);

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
                  brightness(std::move(metal), cos_view, lighting), lowest);
      }
    }
  }

  Vec3 gold(1.0f, 0.6f, 0.2f);
  auto metal = std::make_unique<ReflectiveMaterial>();
  metal->is_reflective = true;
  metal->reflectivity = 0.95f;
  Vec3 seen = look(std::move(metal), gold, 1, BACKGROUND);
  ok &= check("green of gold metal", seen.y / gold.y, 1);
  ok &= check("blue of gold metal", seen.z / gold.z, 1);
  return ok ? 0 : 1;
}
