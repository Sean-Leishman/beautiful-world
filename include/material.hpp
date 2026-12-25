#pragma once

#include "image.hpp"
#include "intersection.hpp"
#include "light.hpp"
#include "ray.hpp"

#include <memory>

class Texture
{
  public:
  PPMImage image;
  bool loaded;

  Texture() : loaded(false) {};
  Texture(const std::string& filename) : loaded(false)
  {
    loaded = image.read_from_file(filename);
  }

  PPMColor get_color(float u, float v) const { return image.get_pixel(u, v); }
};

class Material
{
  public:
  float ks{};
  float kd{};
  int specular_exp{};
  PPMColor diffuse_color;
  PPMColor specular_color;
  bool is_reflective{};
  float reflectivity{};
  bool is_refractive{};
  float refractive_index{};

  std::shared_ptr<Texture> texture;

  Material();
  Material(const Material&);
  Material(float, float, int, PPMColor, PPMColor, bool, float, bool, float,
           std::string);
  virtual ~Material() = default;

  virtual Vec3 emission() const = 0;
  virtual bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                       Ray& scattered) = 0;
  virtual bool get_new_ray(Ray&, Intersection&, Vec3&, Ray&) = 0;
  // The share of light from light_dir that a rough reflection sends towards
  // view_dir. `chance` is how likely scatter() is to pick light_dir for it.
  virtual Vec3 reflect_light(const Vec3&, const Vec3&, const Vec3&,
                             float& chance) const
  {
    chance = 0;
    return {};
  }
};

class DiffuseMaterial : public Material
{
  public:
  DiffuseMaterial() {};
  DiffuseMaterial(const Material& mat);
  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;
  Vec3 emission() const override { return {}; };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
};

class ReflectiveMaterial : public Material
{
  protected:
  float metallic;

  Vec3 sample_ggx(const Vec3& normal, float alpha) const;
  // How much light reflects, and the same tinted by specular_color.
  float reflect_share(float cosTheta) const;
  Vec3 reflect_color(float cosTheta) const;
  float smith_over_cos(float cos_theta, float alpha) const;
  bool is_mirror() const { return reflectivity > 0.9; }
  float alpha() const;

  public:
  ReflectiveMaterial() : metallic(0.1f) {};
  ReflectiveMaterial(const Material& mat);
  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;
  Vec3 reflect_light(const Vec3& normal, const Vec3& view_dir,
                     const Vec3& light_dir, float& chance) const override;
  Vec3 emission() const override { return {}; };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
};

// The droplets of a cloud or the soot in smoke. `forward` is how much light
// carries on the way it was going, from 0 for evenly spread to almost 1.
class CloudMaterial : public Material
{
  private:
  float forward;

  float spread(float cos_turn) const;

  public:
  CloudMaterial(const PPMColor& color, float forward);
  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;
  Vec3 reflect_light(const Vec3& normal, const Vec3& view_dir,
                     const Vec3& light_dir, float& chance) const override;
  Vec3 emission() const override { return {}; };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
};

class RefractiveMaterial : public Material
{
  public:
  RefractiveMaterial() {};
  RefractiveMaterial(const Material& mat);
  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;

  Vec3 emission() const override { return {}; };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
};

class RRMaterial : public Material
{
  private:
  bool set_mat = false;

  public:
  RefractiveMaterial ref_mat;
  ReflectiveMaterial rel_mat;

  void pass_values();

  RRMaterial() {};
  RRMaterial(const Material& mat);
  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;
  Vec3 emission() const override { return {}; };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
};

class EmissiveMaterial : public Material
{
  public:
  AreaLight light;
  EmissiveMaterial() {};
  EmissiveMaterial(const Material&, const AreaLight&);

  bool scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
               Ray& scattered) override;
  Vec3 emission() const override { return light.color.to_vec(); };
  bool get_new_ray(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                   Ray& scattered) override;
  Vec3 calculate_color(Ray&, Intersection&, Ray&) const;
};
