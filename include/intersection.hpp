#pragma once

#include "input.hpp"
#include "vector.hpp"

#include "memory"

enum IntersectionType
{
  NORMAL,
  CAPS,
};

class Shape;

class Intersection
{
  public:
  Vec3 normal;
  Vec3 position;
  float distance{};
  IntersectionType type;
  bool first_hit;
  // Set when a ray hits a model from within. `normal` always faces the ray, so
  // glass cannot tell from that.
  bool inside{};
  float time{}; // copied from the ray by shapes that move

  std::shared_ptr<const Shape> object;

  Intersection() : type(NORMAL), first_hit(true) {};
};
