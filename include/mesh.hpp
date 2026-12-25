#pragma once

#include "shape.hpp"

#include <memory>
#include <string>
#include <vector>

// Reads the triangles of an OBJ file, scaled and then moved to `position`.
// Throws if the file cannot be opened or a face uses a missing point.
std::vector<std::shared_ptr<Triangle>>
load_obj(const std::string& filename, std::shared_ptr<Material> material,
         const Vec3& position, float scale);
