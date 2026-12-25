#include "cloud.hpp"
#include "random.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// How thick a cloud is at each point, worked out once and then looked up.
class CloudGrid
{
  private:
  Vec3 origin;
  double spacing;
  std::vector<float> values;

  public:
  int size[3];

  CloudGrid(const std::vector<Puff>& puffs, float density);
  Vec3 corner(int x, int y, int z) const;
  float value(int x, int y, int z) const;
  // The chance per unit of distance that a ray hits something here.
  float density_at(const Vec3& position) const;
};

// One block of a cloud. A ray may pass through it or hit something at a random
// depth inside, which is more likely where the cloud is thick. The cloud then
// claims the hit, so blocks need no material.
class CloudBlock : public Shape
{
  private:
  std::shared_ptr<const CloudGrid> grid;
  float thickest;

  public:
  CloudBlock(std::shared_ptr<const CloudGrid> grid, const BoundingBox& box,
             float thickest);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }
  Vec2 interpolate_uv(const Intersection*) const override { return {}; }
  bool intersect(const Ray& ray, float tmin, float tmax,
                 Intersection* intersection) const override;
  std::string name() const override { return "Cloud"; };
  void transform(Mat4&) override {}
};

// Perlin noise: smooth, random, about -1 to 1, and 0 at whole numbers.
static double noise(const Vec3& p)
{
  Vec3 cell(std::floor(p.x), std::floor(p.y), std::floor(p.z));
  Vec3 f = p - cell;
  auto smooth = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
  Vec3 s(smooth(f.x), smooth(f.y), smooth(f.z));

  double total = 0;
  for (int i = 0; i < 8; ++i)
  {
    int x = i & 1, y = i >> 1 & 1, z = i >> 2;
    uint32_t hash = (static_cast<int>(cell.x) + x) * 73856093u ^
                    (static_cast<int>(cell.y) + y) * 19349663u ^
                    (static_cast<int>(cell.z) + z) * 83492791u;
    hash = (hash ^ hash >> 15) * 2246822519u;
    hash = (hash ^ hash >> 13) * 3266489917u;
    hash ^= hash >> 16;

    // Each corner slopes towards one of the 12 edges of a cube.
    double u = hash & 1 ? 1 : -1, v = hash & 2 ? 1 : -1;
    int flat = (hash >> 2) % 3;
    double dx = f.x - x, dy = f.y - y, dz = f.z - z;
    double slope = flat == 0   ? u * dy + v * dz
                   : flat == 1 ? u * dx + v * dz
                               : u * dx + v * dy;
    total +=
        slope * (x ? s.x : 1 - s.x) * (y ? s.y : 1 - s.y) * (z ? s.z : 1 - s.z);
  }
  return total;
}

// Round lumps with sharp creases between them, from 0 in a crease to about 1.
static double lumps(Vec3 p)
{
  double total = 0;
  double height = 1;
  for (int octave = 0; octave < 5; ++octave)
  {
    total += height * std::abs(noise(p));
    height /= 2;
    p = p * 2.03f + 17.1f; // off the grid, so the creases do not line up
  }
  return total;
}

CloudGrid::CloudGrid(const std::vector<Puff>& puffs, float density)
{
  constexpr int longest = 256;
  BoundingBox box;
  double lump = 0;
  for (const Puff& puff : puffs)
  {
    box.expand_for({puff.center - puff.radius, puff.center + puff.radius});
    lump += puff.radius / puffs.size();
  }
  Vec3 extent = box.max - box.min;
  origin = box.min;
  spacing = std::max({extent.x, extent.y, extent.z}) / longest;
  for (int axis = 0; axis < 3; ++axis)
    size[axis] = static_cast<int>(std::ceil(extent.get(axis) / spacing)) + 1;
  values.resize(static_cast<size_t>(size[0]) * size[1] * size[2]);

#pragma omp parallel for
  for (int z = 0; z < size[2]; ++z)
    for (int y = 0; y < size[1]; ++y)
      for (int x = 0; x < size[0]; ++x)
      {
        Vec3 p = corner(x, y, z);
        // 1 in the middle of a puff and 0 at its edge.
        double depth = 0;
        for (const Puff& puff : puffs)
          depth =
              std::max(depth, 1.0 - (p - puff.center).length() / puff.radius);
        if (depth == 0)
          continue;

        // The lumps eat into the puffs from the outside.
        depth -= 0.5 * std::max(0.0, 1 - lumps(p / lump));
        values[(static_cast<size_t>(z) * size[1] + y) * size[0] + x] =
            density * std::clamp(depth / 0.15, 0.0, 1.0);
      }
}

Vec3 CloudGrid::corner(int x, int y, int z) const
{
  return origin + Vec3(x * spacing, y * spacing, z * spacing);
}

float CloudGrid::value(int x, int y, int z) const
{
  return values[(static_cast<size_t>(z) * size[1] + y) * size[0] + x];
}

float CloudGrid::density_at(const Vec3& position) const
{
  Vec3 p = (position - origin) / spacing;
  int x = std::clamp(static_cast<int>(p.x), 0, size[0] - 2);
  int y = std::clamp(static_cast<int>(p.y), 0, size[1] - 2);
  int z = std::clamp(static_cast<int>(p.z), 0, size[2] - 2);
  float fx = p.x - x, fy = p.y - y, fz = p.z - z;

  auto along_x = [&](int dy, int dz)
  {
    return std::lerp(value(x, y + dy, z + dz), value(x + 1, y + dy, z + dz),
                     fx);
  };
  return std::lerp(std::lerp(along_x(0, 0), along_x(1, 0), fy),
                   std::lerp(along_x(0, 1), along_x(1, 1), fy), fz);
}

CloudBlock::CloudBlock(std::shared_ptr<const CloudGrid> grid,
                       const BoundingBox& box, float thickest)
    : grid(std::move(grid)), thickest(thickest)
{
  bbox = box;
}

bool CloudBlock::intersect(const Ray& ray, float, float tmax,
                           Intersection* intersection) const
{
  Vec3 inverse{1 / ray.direction.x, 1 / ray.direction.y, 1 / ray.direction.z};
  float enter, leave;
  bbox.crossing(ray, inverse, enter, leave);
  leave = std::min(leave, tmax);

  // Travel as if the whole block were as thick as its thickest point, then
  // ignore as many hits as that made too many.
  double t = std::max(enter, 0.0f);
  do
  {
    t -= std::log(1 - random_double()) / thickest;
    if (t >= leave)
      return false;
  } while (random_double() * thickest >=
           grid->density_at(ray.origin + ray.direction * t));

  intersection->distance = t;
  intersection->position = ray.point_at_parameter(t);
  intersection->normal = Vec3(); // a cloud has no surface to face anywhere
  return true;
}

Cloud::Cloud(const std::vector<Puff>& puffs, float density,
             std::shared_ptr<Material> material)
    : Shape(material), grid(std::make_shared<CloudGrid>(puffs, density))
{
  constexpr int width = 8;
  std::vector<std::shared_ptr<Shape>> blocks;
  for (int z = 0; z < grid->size[2] - 1; z += width)
    for (int y = 0; y < grid->size[1] - 1; y += width)
      for (int x = 0; x < grid->size[0] - 1; x += width)
      {
        int end_x = std::min(x + width, grid->size[0] - 1);
        int end_y = std::min(y + width, grid->size[1] - 1);
        int end_z = std::min(z + width, grid->size[2] - 1);
        float thickest = 0;
        for (int k = z; k <= end_z; ++k)
          for (int j = y; j <= end_y; ++j)
            for (int i = x; i <= end_x; ++i)
              thickest = std::max(thickest, grid->value(i, j, k));

        BoundingBox box{grid->corner(x, y, z),
                        grid->corner(end_x, end_y, end_z)};
        if (thickest == 0)
          continue;
        bbox.expand_for(box);
        blocks.push_back(std::make_shared<CloudBlock>(grid, box, thickest));
      }
  tree.buildBVH(std::move(blocks));
}

float Cloud::density_at(const Vec3& position) const
{
  return grid->density_at(position);
}

bool Cloud::intersect(const Ray& ray, float, float tmax,
                      Intersection* intersection) const
{
  Ray inside = ray;
  inside.hit_distance = tmax;
  if (!tree.intersectBVH(inside, *intersection))
    return false;
  intersection->object = get_shared_ptr();
  return true;
}
