#include "mesh.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
struct Corner
{
  Vec3 point;
  Vec3 normal;
  bool has_normal;
};

// OBJ counts from 1, or backwards from the latest entry if negative.
const Vec3& entry(const std::vector<Vec3>& list, const std::string& index)
{
  int i = std::stoi(index);
  return list.at(i < 0 ? list.size() + i : i - 1);
}

// Reads "point", "point/uv", "point//normal" or "point/uv/normal".
Corner read_corner(const std::string& text, const std::vector<Vec3>& points,
                   const std::vector<Vec3>& normals)
{
  std::istringstream parts(text);
  std::string point, uv, normal;
  std::getline(parts, point, '/');
  std::getline(parts, uv, '/');
  std::getline(parts, normal, '/');

  if (normal.empty())
    return {entry(points, point), Vec3(), false};
  return {entry(points, point), entry(normals, normal), true};
}
} // namespace

std::vector<std::shared_ptr<Triangle>>
load_obj(const std::string& filename, std::shared_ptr<Material> material,
         const Vec3& position, float scale)
{
  std::ifstream file(filename);
  if (!file.is_open())
    throw std::runtime_error("Could not open model: " + filename);

  std::vector<Vec3> points;
  std::vector<Vec3> normals;
  std::vector<std::shared_ptr<Triangle>> triangles;

  std::string line;
  while (std::getline(file, line))
  {
    std::istringstream words(line);
    std::string type;
    words >> type;

    if (type == "v" || type == "vn")
    {
      float x, y, z;
      words >> x >> y >> z;
      if (type == "v")
        points.push_back(Vec3(x, y, z) * scale + position);
      else
        normals.push_back(Vec3::normalize(Vec3(x, y, z)));
    }
    else if (type == "f")
    {
      std::vector<Corner> corners;
      std::string word;
      while (words >> word)
        corners.push_back(read_corner(word, points, normals));

      for (size_t i = 2; i < corners.size(); ++i)
      {
        const Corner& a = corners[0];
        const Corner& b = corners[i - 1];
        const Corner& c = corners[i];
        Vec3 flat =
            Vec3::normalize((b.point - a.point).cross(c.point - a.point));

        auto triangle =
            std::make_shared<Triangle>(a.point, b.point, c.point, material);
        triangle->set_normals(a.has_normal ? a.normal : flat,
                              b.has_normal ? b.normal : flat,
                              c.has_normal ? c.normal : flat);
        triangles.push_back(triangle);
      }
    }
  }
  return triangles;
}
