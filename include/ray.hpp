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
  // When the ray flies, from 0 as the camera opens to 1 as it closes.
  float time = 0;
  // Set when a surface sends the ray on. `chance` is how likely it was to pick
  // this direction, or 0 if it had no choice, as with a mirror.
  bool matte = false;
  float chance = 0;

  // The surface that sent this ray also sampled the lights. This is the ray's
  // share of the credit for finding one that fills `solid_angle`.
  float light_share(float solid_angle) const
  {
    float ratio = chance * solid_angle;
    return chance > 0 ? ratio / (1 + ratio) : 1;
  }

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