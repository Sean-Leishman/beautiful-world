#pragma once

#include "vector.hpp"

#include <memory>


class Intersection;

enum RayType {
  DIRECT,
  SHADOW,
  INDIRECT,
};
class Ray
{
  public:
  Vec3 origin;
  Vec3 direction;
  float hit_distance;
  // Set when a surface sends the ray on. After a matte bounce the lights have
  // already been sampled. `chance` is how likely a rough reflection was to pick
  // this direction, or 0 if it was not a rough reflection.
  bool matte = false;
  float chance = 0;

  Ray();
  Ray(Vec3, Vec3);

  Vec3 point_at_parameter(float dist) const;
  Vec3 point_at_parameter(Vec3 origin, Vec3 dir, float dist) const;
};

class LightRay: public Ray
{
  public:
      LightRay();
      LightRay(Vec3, Vec3);
};

class ShadowRay: public Ray
{
  public:
      ShadowRay();
      ShadowRay(Vec3, Vec3);
};