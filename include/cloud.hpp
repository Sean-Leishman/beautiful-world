#pragma once

#include "bvh.hpp"
#include "shape.hpp"

#include <memory>
#include <vector>

struct Puff
{
  Vec3 center;
  float radius;
};

class CloudGrid;

// A cloud or smoke, made of round puffs that noise eats into. It is split into
// blocks with their own tree, so that rays skip the empty air around it.
class Cloud : public Shape
{
  private:
  std::shared_ptr<const CloudGrid> grid;
  BVHTree tree;

  public:
  Cloud(const std::vector<Puff>& puffs, float density,
        std::shared_ptr<Material> material);

  std::shared_ptr<const Shape> get_shared_ptr() const override
  {
    return shared_from_this();
  }
  Vec2 interpolate_uv(const Intersection*) const override { return {}; }
  bool intersect(const Ray& ray, float tmin, float tmax,
                 Intersection* intersection) const override;
  std::string name() const override { return "Cloud"; };
  void transform(Mat4&) override {}

  // The chance per unit of distance that a ray hits something here.
  float density_at(const Vec3& position) const;
};
