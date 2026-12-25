#pragma once

#include "image.hpp"
#include "vector.hpp"

enum LightType
{
  POINT,
};

class Light
{
  public:
  Vec3 position;
  Vec3 intensity;
  PPMColor color;

  Light(Vec3, Vec3, PPMColor);
  Light(Vec3, Vec3);
  virtual ~Light() {};

  virtual float compute_intensity(float) = 0;
  virtual Vec3 get_position() = 0;
  // Picks a direction from `point` towards the light. Returns the light
  // arriving along it, divided by the chance of picking that direction.
  virtual Vec3 sample(const Vec3& point, Vec3& direction,
                      float& distance) const;
  // How likely sample() is to pick any one direction that reaches the light, or
  // 0 if the light is a point that no other ray can hit.
  virtual float chance(const Vec3&) const { return 0; }
  virtual void transform(Mat4&) = 0;
};

class PointLight : public Light
{
  public:
  ~PointLight() = default;
  PointLight();
  PointLight(Vec3 position, Vec3 intensity);
  float compute_intensity(float) override;
  Vec3 get_position() override;
  void transform(Mat4&) override;
};

class AmbientLight : public Light
{
  public:
  ~AmbientLight() = default;
  AmbientLight();
  AmbientLight(Vec3 intensity, PPMColor color);
  float compute_intensity(float) override;
  Vec3 get_position() override;
  void transform(Mat4&) override;
};

class AreaLight : public Light
{
  public:
  Vec3 normal;
  Vec3 size;
  Vec3 u;
  Vec3 v;

  AreaLight();
  AreaLight(Vec3 position, Vec3 intensity, Vec3 normal, Vec3 size);

  // The path tracer draws an area light as a sphere of this radius.
  float radius() const;
  // Cosine of the angle from the middle of the light, seen from `point`, to its
  // edge.
  double cos_max(const Vec3& point) const;
  Vec3 sample(const Vec3& point, Vec3& direction,
              float& distance) const override;
  float chance(const Vec3& point) const override;

  float compute_intensity(float) override;
  Vec3 get_position() override;
  void transform(Mat4&) override;
};
