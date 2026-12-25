#include "raytracer.hpp"
#include "image.hpp"
#include "ray.hpp"
#include "renderer.hpp"
#include "scene.hpp"

PPMColor BinaryRaytracer::trace_ray(float x, float y)
{
  Ray ray = camera->compute_ray(x, y);
  Intersection hit_info;
  PPMColor color;

  if (!scene->intersect(ray, hit_info))
  {
    color = scene->bg_color;
    return color;
  }
  color = PPMColor(0, 1, 0);
  return color;
}

PPMColor PhongRaytracer::trace_ray(float x, float y)
{
  Ray ray = camera->compute_ray(x, y);
  Intersection hit_info;
  PPMColor final{trace_ray(ray, 0, hit_info)};
  final.clamp();
  // final = final.gamma_correct();
  return final;
}

Vec3 PhongRaytracer::trace_ray(Ray& ray, int depth, Intersection& hit_info)
{
  if (depth >= max_depth)
  {
    return Vec3();
  }
  Vec3 color;

  if (!scene->intersect(ray, hit_info))
  {
    return scene->bg_color.to_vec();
  }

  if (hit_info.object->material->is_reflective &&
      !hit_info.object->material->is_refractive)
  {
    Ray reflect_ray = calculate_reflection_ray(ray, hit_info);
    color = color * (1 - hit_info.object->material->reflectivity) +
            trace_ray(reflect_ray, depth + 1, hit_info);
    return color;
  }

  if (hit_info.object->material->is_refractive &&
      !hit_info.object->material->is_reflective)
  {
    double refraction_ratio =
        hit_info.first_hit ? hit_info.object->material->refractive_index
                           : (1 / hit_info.object->material->refractive_index);
    Ray refract_ray = calculate_refraction_ray(ray, hit_info, refraction_ratio);
    color = color + trace_ray(refract_ray, depth + 1, hit_info);
    return color;
  }

  if (hit_info.object->material->is_reflective &&
      hit_info.object->material->is_refractive)
  {
    Vec3 out_norm = hit_info.normal;
    Vec3 out_dir;
    float refraction_ratio = 1 / hit_info.object->material->refractive_index;
    if (ray.direction.dot(hit_info.normal) < 0)
    {
      out_norm = hit_info.normal * -1;
      refraction_ratio = hit_info.object->material->refractive_index;
    }

    double cos_theta = fmin((ray.direction * -1).dot(out_norm), 1.0);
    double sin_theta = sqrt(1.0 - cos_theta * cos_theta);

    bool cannot_refract = refraction_ratio * sin_theta > 1.0;

    if (!cannot_refract)
    {
      Ray refract_ray =
          calculate_refraction_ray(ray, hit_info, refraction_ratio);
      color = color + trace_ray(refract_ray, depth + 1, hit_info);
      return color;
    }
    else
    {
      Ray reflect_ray = calculate_reflection_ray(ray, hit_info);
      color = color * (1 - hit_info.object->material->reflectivity) +
              trace_ray(reflect_ray, depth + 1, hit_info);
      return color;
    }
  }

  Vec3 ambient = hit_info.object->material->diffuse_color.to_vec() *
                 scene->ambient_light->intensity *
                 scene->ambient_light->color.to_vec();
  Vec3 direct = calculate_direct(hit_info);

  color = color + ambient + direct;

  return color;
}

Vec3 PhongRaytracer::calculate_direct(Intersection& hit_info)
{

  Vec3 view_dir = Vec3::normalize(camera->get_position() - hit_info.position);
  Vec3 color;

  if (hit_info.object->material->texture->loaded)
  {
    Vec2 uv = hit_info.object->interpolate_uv(&hit_info);
    color = hit_info.object->material->texture->get_color(uv.u, uv.v).to_vec();
  }

  for (const auto& light : scene->lights)
  {
    Vec3 light_dir = Vec3::normalize(light->position - hit_info.position);
    Ray shadow_ray{hit_info.position, light_dir};
    Intersection shadow_hit;

    if (scene->object_in_shadow(shadow_ray, hit_info.object, &shadow_hit))
    {
      continue;
    }

    Vec3 H = Vec3::normalize(light_dir + view_dir);

    float NdotL = std::max(hit_info.normal.dot(light_dir), 0.0f);
    Vec3 diffuse = hit_info.object->material->diffuse_color.to_vec() *
                   light->intensity * hit_info.object->material->kd * NdotL;

    float NdotH = std::max(hit_info.normal.dot(H), 0.0f);
    Vec3 specular = hit_info.object->material->specular_color.to_vec() *
                    light->intensity * hit_info.object->material->ks *
                    std::pow(NdotH, hit_info.object->material->specular_exp);

    color = color + (diffuse + specular);
  }
  return color;
}

Ray PhongRaytracer::calculate_refraction_ray(Ray& ray, Intersection& hit_info,
                                             double ir)
{
  bool is_front_face = false;
  // dependent on normal of intersection
  if (ray.direction.dot(hit_info.normal) < 0)
  {
    ir = 1 / ir;
    is_front_face = true;
  }

  Vec3 unit_dir = Vec3::normalize(ray.direction);
  Vec3 dir;
  if (!is_front_face)
  {
    // Intersecting with inside of object so take that normal
    dir = Vec3::refract(unit_dir, hit_info.normal * -1, ir);
  }
  else
  {
    dir = Vec3::refract(unit_dir, hit_info.normal, ir);
  }

  unit_dir = Vec3::normalize(dir);
  return {hit_info.position + unit_dir * 0.000001f, unit_dir};
}

Ray PhongRaytracer::calculate_reflection_ray(Ray& ray, Intersection& hit_info)
{
  Vec3 unit_dir = Vec3::normalize(ray.direction);
  Vec3 reflect_dir = Vec3::reflect(unit_dir, hit_info.normal);
  // reflect() preserves length, so already normalized
  return Ray(hit_info.position + reflect_dir * 0.000001f, reflect_dir);
}

static PPMColor to_display(Vec3 light)
{
  PPMColor color{light};
  color.clamp();
  return color.gamma_correct();
}

// Whether the likely error in a pixel's average is too small to see.
static bool has_settled(float total, float total_squared, int taken)
{
  float mean = total / taken;
  float variance = std::max(0.0f, total_squared / taken - mean * mean);
  float brighter = mean + std::sqrt(variance / taken);
  return to_display(Vec3{brighter, brighter, brighter}).r -
             to_display(Vec3{mean, mean, mean}).r <
         1.0f / 255;
}

PPMColor Pathtracer::trace_ray(float x, float y)
{
  // Light focused by glass is rare, so a pixel checked sooner can miss it and
  // stop too dark.
  constexpr int batch = 512;
  const float brightness = std::exp2(camera->exposure);
  Vec3 sum;
  float total = 0, total_squared = 0;
  int taken = 0;
  while (taken < n_samples)
  {
    Ray ray = camera->compute_ray(x, y);
    Vec3 light = trace_ray(ray, 0) * brightness;
    sum = sum + light;

    float grey = (light.x + light.y + light.z) / 3;
    total += grey;
    total_squared += grey * grey;
    ++taken;
    if (taken % batch == 0 && has_settled(total, total_squared, taken))
      break;
  }
  return to_display(sum / taken);
}

Vec3 Pathtracer::trace_ray(Ray& ray, int depth)
{
  if (depth >= max_depth)
    return Vec3{0.0f, 0.0f, 0.0f};

  Intersection hit_info;
  if (!scene->intersect_bvh(ray, hit_info))
  {
    if (!scene->sky)
      return scene->bg_color.to_vec();
    return scene->sky->light_from(ray.direction) *
           ray.light_share(scene->sky->solid_angle(ray.direction, 0));
  }

  const auto& material = hit_info.object->material;
  Vec3 attenuation;
  Ray scattered;

  if (!material->scatter(ray, hit_info, attenuation, scattered))
    return attenuation;

  // The whole path sees the scene at one moment.
  scattered.time = ray.time;

  if (material->texture->loaded && !material->is_reflective &&
      !material->is_refractive)
  {
    Vec2 uv = hit_info.object->interpolate_uv(&hit_info);
    attenuation = material->texture->get_color(uv.u, uv.v).to_vec();
  }

  Vec3 light;
  // A rough reflection can point into the surface, where its light is lost.
  if (attenuation.dot(attenuation) > 0)
    light = attenuation * trace_ray(scattered, depth + 1);
  // Reaching a light uses up a bounce, so nbounces limits this as well.
  if (depth + 1 < max_depth)
    light = light + calculate_direct_lighting(
                        ray, hit_info, scattered.matte ? attenuation : Vec3());
  return light;
}

// `matte` is the share of light that a matte bounce here sends on.
Vec3 Pathtracer::calculate_direct_lighting(const Ray& ray,
                                           const Intersection& hit_info,
                                           const Vec3& matte)
{
  Vec3 total;
  if (scene->ambient_light)
    total = matte * scene->ambient_light->intensity *
            scene->ambient_light->color.to_vec();

  Vec3 view_dir = ray.direction * -1;
  for (const auto& light : scene->lights)
  {
    Vec3 light_dir;
    float distance;
    Vec3 arriving = light->sample(hit_info.position, light_dir, distance);

    float NdotL = hit_info.normal.dot(light_dir);
    if (NdotL <= 0)
      continue;

    float reflect_chance;
    Vec3 reflected = hit_info.object->material->reflect_light(
        hit_info.normal, view_dir, light_dir, reflect_chance);
    // A bounce can also find the light, so the two share the credit.
    float solid_angle = light->solid_angle(light_dir, distance);
    Vec3 matte_share = matte * NdotL / (1 + NdotL / M_PI * solid_angle);
    reflected = reflected * M_PI / (1 + reflect_chance * solid_angle);
    Vec3 share = matte_share + reflected;
    if (share.dot(share) == 0)
      continue;

    Ray shadow_ray{hit_info.position + light_dir * 0.0001f, light_dir};
    shadow_ray.hit_distance = distance - 0.001f; // stop short of the light
    shadow_ray.time = ray.time;
    Intersection blocker;
    if (!scene->intersect_bvh(shadow_ray, blocker))
      total = total + arriving * share;
  }
  return total;
}
