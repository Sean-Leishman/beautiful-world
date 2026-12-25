#include "material.hpp"
#include "image.hpp"
#include "intersection.hpp"
#include "light.hpp"
#include "random.h"
#include "ray.hpp"
#include "vector.hpp"

Material::Material()
    : ks(1.0f), kd(1.0f), specular_exp(1), diffuse_color(PPMColor()),
      specular_color(PPMColor()), is_reflective(false), reflectivity(1.0f),
      is_refractive(true), refractive_index(1.0f),
      texture(std::make_shared<Texture>())
{
}

Material::Material(const Material& m)
    : ks(m.ks), kd(m.kd), specular_exp(m.specular_exp),
      diffuse_color(m.diffuse_color), specular_color(m.specular_color),
      is_reflective(m.is_reflective), reflectivity(m.reflectivity),
      is_refractive(m.is_refractive), refractive_index(m.refractive_index),
      texture(m.texture)
{
}

DiffuseMaterial::DiffuseMaterial(const Material& mat) : Material(mat) {}
bool DiffuseMaterial::scatter(Ray& ray, Intersection& hit_info,
                              Vec3& attenuation, Ray& scattered)
{
  Vec3 scatter_dir = hit_info.normal + random_unit_vector();
  if (scatter_dir.dot(hit_info.normal) < 0)
    scatter_dir = scatter_dir * -1;
  scatter_dir.normalize();

  scattered = {hit_info.position + scatter_dir * 0.0001f, scatter_dir};
  attenuation = diffuse_color.to_vec();
  return true;
}

bool DiffuseMaterial::get_new_ray(Ray& ray, Intersection& hit_info,
                                  Vec3& attenuation, Ray& scattered)
{
  attenuation = diffuse_color.to_vec() * kd;
  return false;
}

ReflectiveMaterial::ReflectiveMaterial(const Material& mat)
    : Material(mat), metallic(1.0f)
{
}

Vec3 ReflectiveMaterial::sample_ggx(const Vec3& normal, float alpha) const
{
  double u = random_double();
  float phi = 2.0 * M_PI * random_double();
  float theta = acos(sqrt((1.0 - u) / ((alpha * alpha - 1.0) * u + 1.0)));

  Vec3 h;
  h.x = cos(phi) * sin(theta);
  h.y = sin(phi) * sin(theta);
  h.z = cos(theta);

  Vec3 up =
      abs(normal.z) < 0.99 ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(1.0f, 0.0f, 0.0f);
  Vec3 tangent = Vec3::normalize(up.cross(normal));
  Vec3 bitangent = normal.cross(tangent);

  return Vec3::normalize(tangent * h.x + bitangent * h.y + normal * h.z);
}

bool ReflectiveMaterial::scatter(Ray& ray, Intersection& hit_info,
                                 Vec3& attenuation, Ray& scattered)
{
  const Vec3& normal = hit_info.normal;
  Vec3 view_dir = Vec3::normalize(ray.direction) * -1;
  float roughness = std::max(0.05f, 1 - reflectivity);
  float alpha = roughness * roughness;

  Vec3 microfacet_normal =
      reflectivity > 0.9 ? normal : sample_ggx(normal, alpha);
  float HdotV = std::max(microfacet_normal.dot(view_dir), 0.0f);

  Vec3 albedo = diffuse_color.to_vec();
  Vec3 F0 =
      Vec3::mix(Vec3{reflectivity, reflectivity, reflectivity}, albedo, 0.1);
  Vec3 F = fresnelSchlick(HdotV, F0);

  // F of the light reflects and the rest scatters. A ray can only follow one,
  // so each is divided by its chance of being picked.
  float reflect_chance = (F.x + F.y + F.z) / 3;
  Vec3 scatter_dir;
  if (random_double() < reflect_chance)
  {
    scatter_dir = Vec3::reflect(ray.direction, microfacet_normal);
    float NdotV = normal.dot(view_dir);
    float NdotH = normal.dot(microfacet_normal);
    float NdotL = normal.dot(scatter_dir);
    attenuation = Vec3();
    // The GGX distribution cancels, as it also picked the microfacet.
    if (NdotL > 0)
      attenuation =
          F * (smith_over_cos(NdotV, alpha) * smith_over_cos(NdotL, alpha) *
               NdotL * HdotV / (NdotH * reflect_chance));
  }
  else
  {
    scatter_dir = Vec3::normalize(normal + random_unit_vector());
    attenuation = (F * -1 + 1) * albedo / (1 - reflect_chance);
  }

  scattered = {hit_info.position + scatter_dir * 0.0001f, scatter_dir};
  return true;
}

// Schlick's Fresnel Approximation
Vec3 ReflectiveMaterial::fresnelSchlick(float cosTheta, const Vec3& F0) const
{
  return F0 + (F0 * -1 + 1) * pow(1.0f - cosTheta, 5.0f);
}

// Smith's shadowing for GGX, divided by cos_theta so it is safe at grazing
// angles.
float ReflectiveMaterial::smith_over_cos(float cos_theta, float alpha) const
{
  float alpha2 = alpha * alpha;
  return 2 /
         (cos_theta + std::sqrt(alpha2 + (1 - alpha2) * cos_theta * cos_theta));
}

bool ReflectiveMaterial::get_new_ray(Ray& ray, Intersection& hit_info,
                                     Vec3& attenuation, Ray& scattered)
{
  return scatter(ray, hit_info, attenuation, scattered);
}

RefractiveMaterial::RefractiveMaterial(const Material& mat) : Material(mat) {}
bool RefractiveMaterial::scatter(Ray& ray, Intersection& hit_info,
                                 Vec3& attenuation, Ray& scattered)
{
  attenuation = Vec3{1.0f, 1.0f, 1.0f};
  Vec3 out_norm = hit_info.normal;
  Vec3 out_dir;
  float ir = 1 / refractive_index;
  if (ray.direction.dot(hit_info.normal) > 0)
  {
    out_norm = hit_info.normal * -1;
    ir = refractive_index;
  }

  double cos_theta = fmin((ray.direction * -1).dot(out_norm), 1.0);
  double sin_theta = sqrt(1.0 - cos_theta * cos_theta);

  bool cannot_refract = ir * sin_theta > 1.0;

  auto r0 = (1 - ir) / (1 + ir);
  r0 *= r0;
  r0 = r0 + (1 - r0) * pow((1 - cos_theta), 5);

  if (cannot_refract || r0 > random_double())
  {
    Vec3 reflect_dir = Vec3::reflect(ray.direction, out_norm);
    scattered = {hit_info.position + reflect_dir * 0.0001f, reflect_dir};
    return true; // Reflect instead of failing
  }

  out_dir = Vec3::refract(ray.direction, out_norm, ir);
  scattered = {hit_info.position + out_dir * 0.00001f, out_dir};
  return true;
}

bool RefractiveMaterial::get_new_ray(Ray& ray, Intersection& hit_info,
                                     Vec3& attenuation, Ray& scattered)
{
  return scatter(ray, hit_info, attenuation, scattered);
}

RRMaterial::RRMaterial(const Material& mat)
    : Material(mat), ref_mat(mat), rel_mat(mat)
{
}

void RRMaterial::pass_values()
{
  ref_mat.refractive_index = refractive_index;
  ref_mat.reflectivity = reflectivity;

  rel_mat.reflectivity = reflectivity;
  rel_mat.diffuse_color = diffuse_color;
  rel_mat.specular_color = specular_color;
}

bool RRMaterial::scatter(Ray& ray, Intersection& hit_info, Vec3& attenuation,
                         Ray& scattered)
{
  if (!set_mat)
  {
    pass_values();
    set_mat = true;
  }

  if (ref_mat.scatter(ray, hit_info, attenuation, scattered))
  {
    return true;
  }
  return rel_mat.scatter(ray, hit_info, attenuation, scattered);
}

bool RRMaterial::get_new_ray(Ray& ray, Intersection& hit_info,
                             Vec3& attenuation, Ray& scattered)
{
  return scatter(ray, hit_info, attenuation, scattered);
}

EmissiveMaterial::EmissiveMaterial(const Material& mat, const AreaLight& light)
    : Material(mat), light(light)
{
}

bool EmissiveMaterial::scatter(Ray& ray, Intersection& hit_info,
                               Vec3& attenuation, Ray& scattered)
{
  attenuation = light.intensity;
  return false;
}

bool EmissiveMaterial::get_new_ray(Ray& ray, Intersection& hit_info,
                                   Vec3& attenuation, Ray& scattered)
{
  return false;
}
