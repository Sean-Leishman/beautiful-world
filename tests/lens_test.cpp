// Every ray for a pixel should meet at the focus distance. Twice as far away
// they have spread out again, to the width of the lens.

#include "camera.hpp"

#include <algorithm>
#include <iostream>

// How far apart, left to right, the rays of the middle pixel are at `depth`.
static float spread(PRenderHole& camera, float depth)
{
  float left = 1e9f, right = -1e9f;
  for (int i = 0; i < 20000; ++i)
  {
    Ray ray = camera.compute_ray(500, 500);
    float x = ray.point_at_parameter(depth / -ray.direction.z).x;
    left = std::min(left, x);
    right = std::max(right, x);
  }
  return right - left;
}

int main()
{
  constexpr float aperture = 0.5f, focus = 4.0f, pixel = 0.01f;
  PRenderHole camera(1001, 1001, Vec3(), Vec3(0.0f, 0.0f, -1.0f),
                     Vec3(0.0f, 1.0f, 0.0f), 60.0f, 0.0f, aperture, focus);
  camera.defocus = true;

  float sharp = spread(camera, focus);
  float blurred = spread(camera, 2 * focus);
  std::cout << "at the focus distance: " << sharp
            << ", twice as far: " << blurred << "\n";
  return sharp < pixel && std::abs(blurred - aperture) < 0.05f ? 0 : 1;
}
