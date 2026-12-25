#pragma once

#include "bvh.hpp"
#include "intersection.hpp"
#include "light.hpp"
#include "ray.hpp"
#include "shape.hpp"
#include "sky.hpp"
#include "vector.hpp"

#include <memory>
#include <vector>

class Scene
{
  public:
  PPMColor bg_color;
  std::vector<std::shared_ptr<Shape>> shapes;
  std::vector<std::shared_ptr<Light>> lights;

  std::shared_ptr<Light> ambient_light;
  // Replaces bg_color in the path tracer.
  std::shared_ptr<SkyLight> sky;
  BVHTree bvh_tree;

  Scene();
  void add_shape(std::shared_ptr<Shape> shape);
  // Adds the light and a rectangle that rays can see and hit.
  void add_area_light(const AreaLight& light);
  void set_sky(const SkyLight& light);

  bool intersect(const Ray& ray, Intersection& hit_info);
  bool object_in_shadow(const Ray&, std::shared_ptr<const Shape>,
                        Intersection*);
  void build_bvh();
  bool intersect_bvh(const Ray& ray, Intersection& intersection);
  void apply_transform(Mat4& view_matrix);
};
