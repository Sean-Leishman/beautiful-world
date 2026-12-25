# Architecture

## High-level flow

```
main.cpp
  -> Renderer::load_file(input.json)
       -> JSONParser parses scene
       -> builds Camera, Scene, Materials, Shapes, Lights
       -> Scene::build_bvh()
  -> Renderer::render_frame(output.ppm)
       -> picks Raytracer subclass based on rendermode
       -> for each pixel (parallel via OpenMP):
            Raytracer::trace_ray(x, y) -> PPMColor
       -> PPMImage writes the file
```

`main.cpp` is intentionally tiny: parse args, instantiate `Renderer`, call
`load_file` then `render_frame`. All real work is inside the `raytracer_lib`
static library produced by `src/CMakeLists.txt`.

## Components

### Renderer (`include/renderer.hpp`, `src/renderer.cpp`)
Owns the `Scene`, `Camera` (`PRenderHole`), `PPMImage`, and the active
`Raytracer`. Loads materials and textures into an `unordered_map` keyed by
some material name, and assembles shapes/lights from the JSON.

### Raytracer hierarchy (`include/raytracer.hpp`)
- `Raytracer` - abstract base with `trace_ray(float x, float y)`
- `BinaryRaytracer` - returns a flat colour on hit; quick visibility test
- `PhongRaytracer` - recursive Whitted-style with reflection / refraction;
  `max_depth` from `nbounces`
- `Pathtracer` - Monte Carlo integrator with up to `n_samples` per pixel and
  recursive `trace_ray(Ray&, depth)`; computes direct lighting separately
  via `calculate_direct_lighting`

### Scene (`include/scene.hpp`)
Holds shapes, lights, an ambient light, background colour, and a `BVHTree`.
`intersect` falls back to linear iteration; `intersect_bvh` uses the BVH.
`apply_transform` lets you push a view matrix through every shape.

### BVH (`include/bvh.hpp`, `src/bvh.cpp`)
Bounding-volume hierarchy used by `Scene::intersect_bvh`. Built once in
`Scene::build_bvh()` after all shapes are loaded.
Each split is the one with the least box surface times objects, out of 16 slices
along each axis.

### Shapes (`include/shape.hpp`, `src/shape.cpp`)
Polymorphic `Shape` base. JSON supports at least `sphere` and `triangle`
(used heavily by `scripts/animation.py` for floors and walls). Cylinders may
also be present - check `shape.cpp` to confirm.

`mesh` loads an OBJ file as triangles that share one material (`src/mesh.cpp`).
It takes `file` (relative to the working directory), `position`, `scale` and
`material`. Corner normals in the file give smooth shading, and without them
the faces are flat. Texture coordinates and `.mtl` files are ignored.

Any shape can have a `motion`, `[x, y, z]`, which is how far it slides while the
camera is open. The path tracer blurs it, and the other modes show the start.

`cloud` is a cloud or smoke, in the path tracer only (`src/cloud.cpp`). `puffs`
are balls, `[x, y, z, radius]`, and noise eats into them from the outside.
`density` is how thick the middle is: light gets about `1 / density` deep before
it hits something. `color` is the share of light sent on at each hit, and
`forward`, from 0 to almost 1, is how much of it keeps its direction. Light
bounces many times inside a white cloud, so `nbounces` needs to be around 100 or
it comes out dark.

### Materials & textures (`include/material.hpp`)
Phong-style parameters: `kd`, `ks`, `specularexponent`, `diffusecolor`,
`specularcolor`, `isreflective`, `reflectivity`, `isrefractive`,
`refractiveindex`. Textures are PPM images loaded via the `textures` map.

In the path tracer a reflective material is metal: `reflectivity` is how much it
reflects and how polished it is, `specularcolor` tints the reflection, and
`diffusecolor` is the colour of the rest.

### Lights (`include/light.hpp`)
Point lights and area lights. An area light is a rectangle facing `normal` that
shines from both faces. Facing up or down, `size` is its length along x and z;
otherwise it is width and height. The path tracer samples both kinds directly.

### Sky (`include/sky.hpp`)
`scene.sky` names a Radiance `.hdr` picture that surrounds the scene and lights
it, in place of `backgroundcolor`. Path tracer only. Bright parts are sampled
more often, so a small sun does not make the picture grainy.

### Camera (`include/camera.hpp`)
Pinhole camera (`PRenderHole`). JSON fields: `width`, `height`, `position`,
`lookAt`, `upVector`, `fov`, `exposure`, and optionally `aperture` and
`focusDistance`. Only the path tracer uses these last three. `exposure` is in
stops, so each step up doubles the light and 0 leaves it alone. `aperture` is
the width of the lens in scene units and defaults to 0, where everything is
sharp. `focusDistance` defaults to the distance to `lookAt`.

### Image (`include/image.hpp`)
PPM writer. Format is plain ASCII / binary PPM - matches the `*.ppm`
artefacts under `materials/`.

### Math (`include/vector.hpp`, `include/transform.hpp`)
Vec3 / Mat4 helpers used throughout.

### JSON (`include/json.hpp`, `include/input.hpp`)
`include/json.hpp` is vendored `nlohmann::json`. `JSONParser` in `input.hpp`
wraps it for scene loading.

## Build graph

`CMakeLists.txt` (root) configures clang-21, C++20, Release/Debug/RelWithDebInfo
flags, finds OpenMP, then `add_subdirectory(src)` to build `raytracer_lib`
(GLOB of every `src/*.cpp`). The root `add_executable(main ...)` links
`main.cpp` against `raytracer_lib` and `OpenMP::OpenMP_CXX`. LTO is enabled
for Release if `CheckIPOSupported` passes.

Presets (`CMakePresets.json`):
- `default` / `release` - Ninja, Release, clang-21
- `debug` - Debug + AddressSanitizer + UBSan
- `release-lto` - Release with `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON`

## Parallelism

`main.cpp` prints `omp_get_max_threads()` on startup. The per-pixel render
loop in `Renderer::render_frame` is what OpenMP parallelises (look at
`src/renderer.cpp` for the `#pragma omp` directives if you need detail).

## Scene JSON shape

Top-level keys observed in `examples/` and `scripts/animation.py`:

- `rendermode` - `"binary"` | `"phong"` | `"pathtracer"`
- `nbounces` - recursion / path depth (phong & pathtracer)
- `nsamples` - most samples a pixel may take (pathtracer); smooth ones stop early
- `camera` - object as described above
- `scene.backgroundcolor` - `[r, g, b]`
- `scene.sky` - optional `.hdr` file (pathtracer)
- `scene.lightsources` - list of lights (`pointlight`, `arealight`)
- `scene.shapes` - list of shapes (`sphere`, `cylinder`, `triangle`, `mesh`)
  with embedded `material`
