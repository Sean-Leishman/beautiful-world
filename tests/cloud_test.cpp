// Black smoke only blocks light. How much gets through should follow from how
// thick the smoke is along the way.

#include "cloud.hpp"
#include "raytracer.hpp"
#include "scene.hpp"

#include <cmath>
#include <iostream>

int main()
{
  std::vector<Puff> puffs{{Vec3(0.0f, 0.0f, 0.0f), 1.0f},
                          {Vec3(0.9f, 0.4f, 0.2f), 0.7f}};
  auto cloud = std::make_shared<Cloud>(
      puffs, 3,
      std::make_shared<CloudMaterial>(PPMColor(0.0f, 0.0f, 0.0f), 0.0f));
  Scene scene;
  scene.bg_color = PPMColor(1.0f, 1.0f, 1.0f);
  scene.add_shape(cloud);
  scene.build_bvh();

  PRenderHole camera;
  Pathtracer pathtracer(&scene, &camera, 5, 1);
  bool ok = true;
  for (float height : {-0.61f, -0.32f, 0.03f, 0.37f, 0.74f})
  {
    Vec3 origin(-4.0f, height, 0.4f);
    Vec3 direction = Vec3::normalize(Vec3(1.0f, 0.02f, -0.05f));

    double thickness = 0;
    constexpr double step = 0.0005;
    for (double t = 2; t < 7; t += step)
    {
      Vec3 at = origin + direction * t;
      bool inside = false;
      for (const Puff& puff : puffs)
        inside |= (at - puff.center).length() < puff.radius;
      if (inside)
        thickness += cloud->density_at(at) * step;
    }

    constexpr int samples = 200000;
    double seen = 0;
    for (int i = 0; i < samples; ++i)
    {
      Ray ray{origin, direction};
      seen += pathtracer.trace_ray(ray, 0).x / samples;
    }
    double expected = std::exp(-thickness);
    bool same = std::abs(seen - expected) < 0.005 && expected < 0.95;
    std::cout << (same ? "ok    " : "FAIL  ") << "height " << height << ": "
              << seen << ", expected " << expected << "\n";
    ok &= same;
  }
  return ok ? 0 : 1;
}
