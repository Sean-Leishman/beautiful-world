#pragma once

#include "light.hpp"

#include <string>
#include <vector>

// A picture wrapped around the whole scene that lights it. The top row is
// straight up and the middle column is towards -z.
class SkyLight : public Light
{
  private:
  int width;
  int height;
  std::vector<Vec3> pixels;
  // Running total of the light from each pixel, so bright ones are picked more.
  std::vector<double> running_total;

  Vec3 pixel(int x, int y) const;
  double pixel_solid_angle(int y) const;

  public:
  SkyLight(int width, int height, std::vector<Vec3> pixels);

  Vec3 light_from(const Vec3& direction) const;
  Vec3 sample(const Vec3& point, Vec3& direction,
              float& distance) const override;
  float solid_angle(const Vec3& direction, float distance) const override;

  float compute_intensity(float) override { return 0; }
  Vec3 get_position() override { return position; }
  void transform(Mat4&) override {}
};

// Reads a Radiance .hdr picture. Throws if it cannot.
SkyLight load_sky(const std::string& filename);
