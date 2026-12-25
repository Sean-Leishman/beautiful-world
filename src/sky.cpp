#include "sky.hpp"
#include "random.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>

SkyLight::SkyLight(int width, int height, std::vector<Vec3> pixels)
    : Light(Vec3(), Vec3()), width(width), height(height),
      pixels(std::move(pixels))
{
  auto grey = [&](int x, int y)
  {
    Vec3 color = pixel(x, y);
    return (color.x + color.y + color.z) / 3;
  };

  // light_from() blends neighbouring pixels, so a dark pixel beside the sun is
  // bright too and has to be picked as often.
  constexpr double blend[] = {0.125, 0.75, 0.125};
  double total = 0;
  for (int y = 0; y < height; ++y)
  {
    for (int x = 0; x < width; ++x)
    {
      double brightness = 1e-6; // so that no direction is impossible
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
          brightness += blend[dy + 1] * blend[dx + 1] * grey(x + dx, y + dy);
      total += brightness * pixel_solid_angle(y);
      running_total.push_back(total);
    }
  }
}

// Wraps around sideways and stops at the top and bottom.
Vec3 SkyLight::pixel(int x, int y) const
{
  x = (x + width) % width;
  y = std::clamp(y, 0, height - 1);
  return pixels[y * width + x];
}

double SkyLight::pixel_solid_angle(int y) const
{
  return 2 * M_PI / width *
         (std::cos(M_PI * y / height) - std::cos(M_PI * (y + 1) / height));
}

Vec3 SkyLight::light_from(const Vec3& direction) const
{
  float x = (0.5 + std::atan2(direction.x, -direction.z) / (2 * M_PI)) * width;
  float y = std::acos(std::clamp(direction.y, -1.0, 1.0)) / M_PI * height;
  int left = std::floor(x - 0.5f);
  int top = std::floor(y - 0.5f);
  float right_share = x - 0.5f - left;
  float bottom_share = y - 0.5f - top;

  return Vec3::mix(
      Vec3::mix(pixel(left, top), pixel(left + 1, top), right_share),
      Vec3::mix(pixel(left, top + 1), pixel(left + 1, top + 1), right_share),
      bottom_share);
}

float SkyLight::solid_angle(const Vec3& direction, float) const
{
  int x = (0.5 + std::atan2(direction.x, -direction.z) / (2 * M_PI)) * width;
  int y = std::acos(std::clamp(direction.y, -1.0, 1.0)) / M_PI * height;
  size_t i = std::min(y, height - 1) * width + std::min(x, width - 1);
  double share = running_total[i] - (i > 0 ? running_total[i - 1] : 0);
  return pixel_solid_angle(i / width) * running_total.back() / share;
}

Vec3 SkyLight::sample(const Vec3&, Vec3& direction, float& distance) const
{
  auto picked = std::upper_bound(running_total.begin(), running_total.end(),
                                 random_double() * running_total.back());
  int i = std::min<int>(picked - running_total.begin(), pixels.size() - 1);

  // Keeping off the very edge stops rounding from landing in the next pixel,
  // which can be far less likely to be picked.
  double u = (i % width + random_double(0.001, 0.999)) / width;
  double top = std::cos(M_PI * (i / width) / height);
  double bottom = std::cos(M_PI * (i / width + 1) / height);
  double up = top + (bottom - top) * random_double(0.001, 0.999);

  double angle = (u - 0.5) * 2 * M_PI;
  double flat = std::sqrt(1 - up * up);
  direction = Vec3(std::sin(angle) * flat, up, -std::cos(angle) * flat);
  distance = std::numeric_limits<float>::max();
  return light_from(direction) * (solid_angle(direction, distance) / M_PI);
}

SkyLight load_sky(const std::string& filename)
{
  std::ifstream file(filename, std::ios::binary);
  auto check = [&](bool ok)
  {
    if (!ok)
      throw std::runtime_error("Could not read sky: " + filename);
  };

  std::string line;
  std::getline(file, line);
  check(line.starts_with("#?"));
  while (std::getline(file, line) && !line.empty())
  {
  }

  std::string y_axis, x_axis;
  int width = 0, height = 0;
  std::getline(file, line);
  std::istringstream(line) >> y_axis >> height >> x_axis >> width;
  check(y_axis == "-Y" && x_axis == "+X" && width > 0 && height > 0);

  std::vector<Vec3> pixels;
  std::vector<unsigned char> row(width * 4);
  for (int y = 0; y < height; ++y)
  {
    file.read(reinterpret_cast<char*>(row.data()), 4);
    // A row that starts 2, 2, width is packed: each of its four channels is a
    // list of runs (count over 128, then the value) and plain stretches.
    if (width >= 8 && row[0] == 2 && row[1] == 2 &&
        row[2] * 256 + row[3] == width)
    {
      for (int channel = 0; channel < 4; ++channel)
      {
        for (int x = 0; x < width;)
        {
          int count = file.get();
          bool run = count > 128;
          if (run)
            count -= 128;
          check(file.good() && count > 0 && x + count <= width);
          int value = run ? file.get() : 0;
          for (int i = 0; i < count; ++i)
            row[x++ * 4 + channel] = run ? value : file.get();
        }
      }
    }
    else
    {
      file.read(reinterpret_cast<char*>(row.data()) + 4, row.size() - 4);
    }
    check(file.good());

    for (int x = 0; x < width; ++x)
    {
      const unsigned char* p = &row[x * 4];
      float scale = p[3] ? std::ldexp(1.0f, p[3] - 136) : 0;
      pixels.push_back(Vec3(p[0] * scale, p[1] * scale, p[2] * scale));
    }
  }
  return SkyLight(width, height, std::move(pixels));
}
