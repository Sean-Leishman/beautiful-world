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
  // arriving along it, divided by pi and the chance of picking that direction.
  virtual Vec3 sample(const Vec3& point, Vec3& direction,
                      float& distance) const;
  // How large the light looks from `distance` away along `direction`, as a
  // solid angle. sample() picks any one direction with a chance of 1 over this.
  virtual float solid_angle(const Vec3&, float) const { return 0; }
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

  // A point on the light. Its edges are at -0.5 and 0.5.
  Vec3 at(float s, float t) const;
  Vec3 sample(const Vec3& point, Vec3& direction,
              float& distance) const override;
  float solid_angle(const Vec3& direction, float distance) const override;

  float compute_intensity(float) override;
  Vec3 get_position() override;
  void transform(Mat4&) override;
};
