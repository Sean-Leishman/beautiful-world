// A square loaded from an OBJ file lands where it was put, is shaded smoothly
// between its corner normals, and knows which side a ray came from.

#include "mesh.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>

static bool close(const Vec3& a, const Vec3& b)
{
  return (a - b).length() < 0.001f;
}

int main()
{
  auto path =
      std::filesystem::temp_directory_path() / "raucous_wart_square.obj";
  std::ofstream(path) << "# leans left on the left and right on the right\n"
                         "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n"
                         "vt 0 0\nvn -1 0 1\nvn 1 0 1\n"
                         "f 1/1/1 2/1/2 3//2 -1//1\n";
  auto square = load_obj(path, std::make_shared<DiffuseMaterial>(),
                         Vec3(10.0f, 0.0f, 0.0f), 2.0f);
  std::filesystem::remove(path);

  auto hit = [&](float x, float direction)
  {
    Ray ray{Vec3(x, 0.5f, -5 * direction), Vec3(0.0f, 0.0f, direction)};
    Intersection result;
    for (const auto& triangle : square)
      triangle->intersect(ray, 0.001f, 100.0f, &result);
    return result;
  };

  Intersection middle = hit(10, -1), right = hit(11.99f, -1);
  Intersection behind = hit(10, 1), miss = hit(12.01f, -1);
  float half = std::sqrt(0.5f);

  bool ok = square.size() == 2 && !miss.object &&
            close(middle.position, Vec3(10.0f, 0.5f, 0.0f)) &&
            close(middle.normal, Vec3(0.0f, 0.0f, 1.0f)) && !middle.inside &&
            (right.normal - Vec3(half, 0.0f, half)).length() < 0.01f &&
            close(behind.normal, Vec3(0.0f, 0.0f, -1.0f)) && behind.inside;
  std::cout << (ok ? "ok" : "FAIL") << ": " << square.size()
            << " triangles, middle " << middle.normal << ", right "
            << right.normal << ", behind " << behind.normal << "\n";
  return ok ? 0 : 1;
}
