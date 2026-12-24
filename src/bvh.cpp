#include "bvh.hpp"

#include <algorithm>
#include <memory>
#include <vector>

BVHNode::BVHNode(std::vector<std::shared_ptr<Shape>> shapes)
    : objects(std::move(shapes)) {};
void BVHTree::buildBVH(std::vector<std::shared_ptr<Shape>> objects)
{
  root = _buildBVH(std::move(objects));
}

std::unique_ptr<BVHNode>
BVHTree::_buildBVH(std::vector<std::shared_ptr<Shape>> objects)
{
  if (objects.size() <= threshold)
  {
    auto node = std::make_unique<BVHNode>(std::move(objects));
    update_bounding_box(node.get());
    return node;
  }

  auto [leftObjects, rightObjects] = split_objects(objects);

  std::unique_ptr<BVHNode> leftChild = _buildBVH(std::move(leftObjects));
  std::unique_ptr<BVHNode> rightChild = _buildBVH(std::move(rightObjects));

  auto node = std::make_unique<BVHNode>();
  node->left = std::move(leftChild);
  node->right = std::move(rightChild);
  update_bounding_box(node.get());

  return node;
}

void BVHTree::update_bounding_box(BVHNode* node)
{
  if (!node)
    return;

  BoundingBox new_box;
  new_box.max = {std::numeric_limits<float>::lowest(),
                 std::numeric_limits<float>::lowest(),
                 std::numeric_limits<float>::lowest()};
  new_box.min = {std::numeric_limits<float>::max(),
                 std::numeric_limits<float>::max(),
                 std::numeric_limits<float>::max()};

  if (node->left)
  {
    new_box.expand_for(node->left->bbox);
  }
  if (node->right)
  {
    new_box.expand_for(node->right->bbox);
  }

  if (node->is_leaf())
  {
    for (const auto& object : node->objects)
    {
      new_box.expand_for(object->bbox);
    }
  }

  node->bbox = new_box;
}

std::pair<BVHTree::Shapes, BVHTree::Shapes>
BVHTree::split_objects(BVHTree::Shapes& objects)
{
  Vec3 lowest = objects[0]->bbox.centroid();
  Vec3 highest = lowest;
  for (const auto& obj : objects)
  {
    lowest = lowest.min(obj->bbox.centroid());
    highest = highest.max(obj->bbox.centroid());
  }

  // Halve the objects along the axis they are most spread out on.
  Vec3 spread = highest - lowest;
  int axis = 0;
  if (spread.get(1) > spread.get(axis))
    axis = 1;
  if (spread.get(2) > spread.get(axis))
    axis = 2;

  auto middle = objects.begin() + objects.size() / 2;
  std::nth_element(
      objects.begin(), middle, objects.end(),
      [axis](const auto& a, const auto& b)
      { return a->bbox.centroid().get(axis) < b->bbox.centroid().get(axis); });
  return {Shapes(objects.begin(), middle), Shapes(middle, objects.end())};
}

bool BVHTree::intersectBVH(Ray& ray, Intersection& hit_info)
{
  return intersectBVH(root.get(), ray, hit_info);
}

bool BVHTree::intersectBVH(BVHNode* node, Ray& ray, Intersection& hit_info)
{
  if (!node || !node->bbox.intersect(ray))
    return false;

  if (node->is_leaf())
  {
    float hit_distance = ray.hit_distance;

    Intersection rt;
    bool hit = false;
    for (auto const& obj : node->objects)
    {
      if (obj->intersect(ray, 0.0001f, hit_distance, &rt))
      {
        if (rt.distance < hit_distance)
        {
          hit = true;
          hit_distance = rt.distance;
          hit_info = rt;

          ray.hit_distance = hit_distance;
        }
      }
    }
    return hit;
  }

  bool hit_left = intersectBVH(node->left.get(), ray, hit_info);
  bool hit_right = intersectBVH(node->right.get(), ray, hit_info);
  return hit_left || hit_right;
}
