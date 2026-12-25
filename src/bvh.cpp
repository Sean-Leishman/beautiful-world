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

  // Cut each axis into slices and try splitting between every two. A ray hits
  // a box about as often as the box has surface, so the best split has the
  // least surface times objects.
  constexpr int slices = 16;
  auto slice_of = [&](const std::shared_ptr<Shape>& object, int axis)
  {
    float along = object->bbox.centroid().get(axis) - lowest.get(axis);
    float width = highest.get(axis) - lowest.get(axis);
    return std::min(slices - 1, static_cast<int>(along / width * slices));
  };

  float best_cost = std::numeric_limits<float>::max();
  int best_axis = -1;
  int best_slice = 0;
  for (int axis = 0; axis < 3; ++axis)
  {
    if (highest.get(axis) <= lowest.get(axis))
      continue;

    BoundingBox boxes[slices];
    int counts[slices] = {};
    for (const auto& object : objects)
    {
      int slice = slice_of(object, axis);
      boxes[slice].expand_for(object->bbox);
      ++counts[slice];
    }

    float right_costs[slices] = {};
    BoundingBox box;
    int count = 0;
    for (int i = slices - 1; i > 0; --i)
    {
      box.expand_for(boxes[i]);
      count += counts[i];
      right_costs[i] = count > 0 ? count * box.surface() : 0;
    }

    box = BoundingBox();
    count = 0;
    for (int i = 0; i < slices - 1; ++i)
    {
      box.expand_for(boxes[i]);
      count += counts[i];
      if (count == 0 || count == static_cast<int>(objects.size()))
        continue;
      float cost = count * box.surface() + right_costs[i + 1];
      if (cost < best_cost)
      {
        best_cost = cost;
        best_axis = axis;
        best_slice = i;
      }
    }
  }

  // Everything has the same middle, so no split is better than another.
  auto middle = objects.begin() + objects.size() / 2;
  if (best_axis >= 0)
    middle =
        std::partition(objects.begin(), objects.end(), [&](const auto& object)
                       { return slice_of(object, best_axis) <= best_slice; });
  return {Shapes(objects.begin(), middle), Shapes(middle, objects.end())};
}

bool BVHTree::intersectBVH(Ray& ray, Intersection& hit_info) const
{
  Vec3 inverse{1 / ray.direction.x, 1 / ray.direction.y, 1 / ray.direction.z};
  return intersectBVH(root.get(), ray, inverse, hit_info);
}

bool BVHTree::intersectBVH(BVHNode* node, Ray& ray, const Vec3& inverse,
                           Intersection& hit_info) const
{
  if (!node || !node->bbox.intersect(ray, inverse))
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

  // A hit in the nearer box often rules out the other one.
  BVHNode* near = node->left.get();
  BVHNode* far = node->right.get();
  if ((far->bbox.centroid() - near->bbox.centroid()).dot(ray.direction) < 0)
    std::swap(near, far);
  bool hit_near = intersectBVH(near, ray, inverse, hit_info);
  bool hit_far = intersectBVH(far, ray, inverse, hit_info);
  return hit_near || hit_far;
}
