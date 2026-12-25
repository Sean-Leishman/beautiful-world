#include "renderer.hpp"
#include "camera.hpp"
#include "cloud.hpp"
#include "input.hpp"
#include "scene.hpp"
#include "shape.hpp"

#include "json.hpp"
#include "light.hpp"
#include "material.hpp"
#include "mesh.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <omp.h>

void Renderer::render_frame(const std::string& save_file)
{
  std::cout << "Building BVH tree..." << std::flush;
  scene.build_bvh();
  std::cout << " done\n";

  const int total_pixels = image_width * image_height;
  std::cout << "Image: " << image_width << "x" << image_height << " ("
            << total_pixels << " pixels)\n";

  int num_threads = omp_get_max_threads();
  std::cout << "Threads: " << num_threads << "\n";
  std::cout << "Rendering:\n";

  std::atomic<int> pixels_done{0};
  auto start_time = std::chrono::high_resolution_clock::now();

  constexpr int bar_width = 50;

#pragma omp parallel for schedule(dynamic, 1000)
  for (int pixel_idx = 0; pixel_idx < total_pixels; ++pixel_idx)
  {
    int x = pixel_idx % image_width;
    int y = pixel_idx / image_width;
    PPMColor color =
        raytracer->trace_ray(static_cast<float>(x), static_cast<float>(y));
    image.set_pixel(x, y, color);

    int done = ++pixels_done;
    if (done % 5000 == 0 || done == total_pixels)
    {
#pragma omp critical
      {
        float progress = static_cast<float>(done) / total_pixels;
        int filled = static_cast<int>(progress * bar_width);

        auto now = std::chrono::high_resolution_clock::now();
        auto elapsed =
            std::chrono::duration<double>(now - start_time).count();
        double eta = (elapsed / progress) - elapsed;

        std::cout << "\r  [";
        for (int i = 0; i < bar_width; ++i)
        {
          if (i < filled)
            std::cout << "=";
          else if (i == filled)
            std::cout << ">";
          else
            std::cout << " ";
        }
        std::cout << "] " << std::fixed << std::setprecision(1)
                  << (progress * 100) << "% "
                  << "ETA: " << std::setprecision(0) << eta << "s    "
                  << std::flush;
      }
    }
  }

  auto end_time = std::chrono::high_resolution_clock::now();
  auto total_time =
      std::chrono::duration<double>(end_time - start_time).count();

  std::cout << "\n  Completed in " << std::fixed << std::setprecision(2)
            << total_time << "s\n";

  std::filesystem::path path(std::filesystem::current_path());
  path /= save_file;
  std::cout << "Saving to: " << path << "\n";
  image.save_to_file(path);
}

std::unique_ptr<Material> Renderer::load_material(const nlohmann::json& j)
{
  bool is_reflective = j["isreflective"];
  bool is_refractive = j["isrefractive"];

  std::shared_ptr<Texture> texture;

  if (j.contains("texture"))
  {
    std::string key = j["texture"];
    if (textures.find(key) == textures.end())
    {
      std::filesystem::path filename(std::filesystem::current_path());
      filename /= key;
      auto ptr = std::make_shared<Texture>(filename.string());

      textures.insert(std::make_pair(key, std::move(ptr)));
    }
    auto texture_ptr = textures.find(key);
    texture = texture_ptr->second;
  }
  else
  {
    texture = std::make_shared<Texture>();
  }

  std::unique_ptr<Material> material;
  if (is_reflective && is_refractive)
  {
    material = std::make_unique<RRMaterial>();
  }
  else if (is_reflective)
  {
    material = std::make_unique<ReflectiveMaterial>();
  }
  else if (is_refractive)
  {
    material = std::make_unique<RefractiveMaterial>();
  }
  else
  {
    material = std::make_unique<DiffuseMaterial>();
  }

  material->ks = j["ks"];
  material->kd = j["kd"];
  material->specular_exp = j["specularexponent"];
  material->diffuse_color = PPMColor(j["diffusecolor"]);
  material->specular_color = PPMColor(j["specularcolor"]);
  material->refractive_index = j["refractiveindex"];
  material->reflectivity = j["reflectivity"];
  material->texture = std::move(texture);
  material->is_reflective = is_reflective;
  material->is_refractive = is_refractive;

  return material;
}

void Renderer::load_lights(const nlohmann::json& lights)
{
  scene.ambient_light = std::make_shared<AmbientLight>(Vec3(0.0f, 0.0f, 0.0f),
                                                       Vec3(0.0f, 0.0f, 0.0f));
  for (const auto& light : lights)
  {
    std::string type = light["type"];
    std::shared_ptr<Light> new_light;

    if (type == "pointlight")
    {
      std::vector<float> position = light["position"];
      std::vector<float> intensity = light["intensity"];

      new_light = std::make_shared<PointLight>(position, intensity);
      scene.lights.push_back(new_light);
    }
    else if (type == "ambientlight")
    {
      std::vector<float> intensity = light["intensity"];
      PPMColor color{light["color"]};
      new_light = std::make_shared<AmbientLight>(intensity, color);
      scene.ambient_light = new_light;
    }
    else if (type == "arealight")
    {
      std::vector<float> position = light["position"];
      std::vector<float> intensity = light["intensity"];
      std::vector<float> size = light["size"];
      std::vector<float> normal = light["normal"];

      auto area_light = AreaLight(position, intensity, normal, size);

      if (input_render == "pathtracer")
        scene.add_area_light(area_light);
      else
        scene.lights.push_back(std::make_shared<AreaLight>(area_light));
    }
  }
}

void Renderer::load_shapes(const nlohmann::json& shapes)
{
  for (const auto& shape : shapes)
  {
    std::string type = shape["type"];
    std::shared_ptr<Shape> new_shape;
    auto add = [&](std::shared_ptr<Shape> added)
    {
      if (shape.contains("motion"))
      {
        std::vector<float> motion = shape["motion"];
        added = std::make_shared<MovingShape>(added, Vec3{motion});
      }
      scene.add_shape(added);
    };

    if (type == "sphere")
    {
      std::vector<float> center = shape["center"];
      float radius = shape["radius"];

      std::unique_ptr<Material> material;
      if (shape.contains("material"))
      {
        material = load_material(shape["material"]);
      }

      new_shape =
          std::make_shared<Sphere>(Vec3{center}, radius, std::move(material));
    }
    else if (type == "cylinder")
    {
      std::vector<float> center = shape["center"];
      std::vector<float> axis = shape["axis"];
      float radius = shape["radius"];
      float height = shape["height"];

      std::unique_ptr<Material> material;
      if (shape.contains("material"))
      {
        material = load_material(shape["material"]);
      }
      new_shape = std::make_shared<Cylinder>(Vec3{center}, Vec3{axis}, radius,
                                             height, std::move(material));
    }
    else if (type == "triangle")
    {
      std::vector<float> v0 = shape["v0"];
      std::vector<float> v1 = shape["v1"];
      std::vector<float> v2 = shape["v2"];

      std::unique_ptr<Material> material;
      if (shape.contains("material"))
      {
        material = load_material(shape["material"]);
      }
      new_shape = std::make_shared<Triangle>(Vec3{v0}, Vec3{v1}, Vec3{v2},
                                             std::move(material));
    }
    else if (type == "mesh")
    {
      std::filesystem::path path(std::filesystem::current_path());
      path /= shape["file"].get<std::string>();
      std::vector<float> position = shape["position"];

      for (auto& triangle : load_obj(path, load_material(shape["material"]),
                                     Vec3{position}, shape["scale"]))
        add(triangle);
    }
    else if (type == "cloud" && input_render == "pathtracer")
    {
      std::vector<Puff> puffs;
      for (const std::vector<float> puff : shape["puffs"])
        puffs.push_back({Vec3(puff[0], puff[1], puff[2]), puff[3]});

      new_shape = std::make_shared<Cloud>(
          puffs, shape["density"],
          std::make_shared<CloudMaterial>(PPMColor(shape["color"]),
                                          shape["forward"]));
    }

    if (new_shape != nullptr)
    {
      add(new_shape);
    }
  }
}

int Renderer::load_file(const std::string& filename)
{
  std::filesystem::path path(std::filesystem::current_path());
  path /= filename;
  parser.read_file(path.string());

  input_render = parser.get<std::string>("rendermode");

  image_width = parser.get<int>("camera", "width");
  image_height = parser.get<int>("camera", "height");

  image.set(image_width, image_height, 255);

  auto position = parser.get<std::vector<float>>("camera", "position");
  auto lookAt = parser.get<std::vector<float>>("camera", "lookAt");
  auto upVector = parser.get<std::vector<float>>("camera", "upVector");
  auto fov = parser.get<float>("camera", "fov");
  auto exposure = parser.get<float>("camera", "exposure");

  auto camera_json = parser.get<nlohmann::json>("camera");
  float aperture = camera_json.value("aperture", 0.0f);
  float focus_distance = camera_json.value(
      "focusDistance", (Vec3(position) - Vec3(lookAt)).length());

  camera = PRenderHole{image_width,  image_height,   Vec3(position),
                       Vec3(lookAt), Vec3(upVector), fov,
                       exposure,     aperture,       focus_distance};

  auto scene_json = parser.get<nlohmann::json>("scene");
  auto bg = scene_json["backgroundcolor"];
  scene.bg_color = PPMColor{bg};

  auto shapes = parser.get<std::vector<nlohmann::json>>("scene", "shapes");
  load_shapes(shapes);

  if (scene_json.contains("lightsources"))
  {
    load_lights(
        parser.get<std::vector<nlohmann::json>>("scene", "lightsources"));
  }

  if (input_render == std::string("binary"))
  {
    raytracer = std::make_unique<BinaryRaytracer>(&scene, &camera);
  }
  else if (input_render == std::string("phong"))
  {
    nbounces = parser.get<int>("nbounces");
    raytracer = std::make_unique<PhongRaytracer>(&scene, &camera, nbounces);
  }
  else if (input_render == std::string("pathtracer"))
  {
    nbounces = parser.get<int>("nbounces");
    int nsamples = parser.get<int>("nsamples");
    raytracer =
        std::make_unique<Pathtracer>(&scene, &camera, nbounces, nsamples);
    camera.defocus = true;
    if (scene_json.contains("sky"))
    {
      std::filesystem::path sky(std::filesystem::current_path());
      sky /= scene_json["sky"].get<std::string>();
      scene.set_sky(load_sky(sky));
    }
  }
  else
  {
    throw std::runtime_error("Raytracer not initialised");
  }

  // scene.apply_transform(camera.transform_matrix);

  return 0;
}

Renderer::Renderer() {}
