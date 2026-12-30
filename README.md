# kEn

[![CI](https://github.com/kubazuch/kEn/actions/workflows/ci.yml/badge.svg?branch=main&event=push)](https://github.com/kubazuch/kEn/actions/workflows/ci.yml)
[![Build](https://github.com/kubazuch/kEn/actions/workflows/release.yml/badge.svg?branch=main&event=push)](https://github.com/kubazuch/kEn/actions/workflows/release.yml)

A 3D game engine written in C++23 for self-education, featuring a custom math library, OpenGL renderer (4.5 or newer), a component-based scene graph, and an event system.

Greatly influenced by [TheCherno](https://github.com/TheCherno)'s [Game Engine](https://www.youtube.com/playlist?list=PLlrATfBNZ98dC-V-N3m0Go4deliWHPFwT) series and [Hazel](https://github.com/TheCherno/Hazel), as well as my previous [Java project](https://github.com/kubazuch/KuZuEngine-old).

The project structure originates from [resin](https://github.com/gizmokis/resin), a project I contributed to, and was further refined following [eray](https://github.com/migoox/eray), which also used resin as its base.

## Modules

| Module | Description |
| ------ | ----------- |
| **mEn** | Header-only C++23 math library -- vectors, matrices, quaternions, GLSL-style free functions |
| **kEn** | 3D rendering/engine library -- OpenGL backend, layer stack, event system, scene graph |
| **Sandbox** | Demo application that consumes kEn |

## Requirements

- CMake 3.30+
- C++23 compiler: MSVC (VS 2022), GCC 14, or Clang
- Ninja (recommended for dev builds)

All other dependencies are fetched automatically via CMake's `FetchContent`:
[GLAD](https://github.com/Dav1dde/glad) v2.0.8 (OpenGL 4.6), [GLFW](https://github.com/glfw/glfw) 3.4, [ImGui](https://github.com/ocornut/imgui) 1.92.6-docking, [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) 1.83, [ImPlot](https://github.com/epezent/implot) 1.1, [assimp](https://github.com/assimp/assimp) 6.0.4, [nativefiledialog-extended](https://github.com/btzy/nativefiledialog-extended) 1.3.0, [spdlog](https://github.com/gabime/spdlog) 1.17.0, [stb](https://github.com/nothings/stb)

## Building

The project uses [CMake Presets](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html).

### Windows (MSVC + Ninja)

```bash
# Debug
cmake --preset=windows-msvc-debug
cmake --build --preset=windows-msvc-debug

# Release
cmake --preset=windows-msvc-release
cmake --build --preset=windows-msvc-release
```

### Windows (Clang + Ninja)

```bash
# Debug
cmake --preset=windows-clang-debug
cmake --build --preset=windows-clang-debug

# Release
cmake --preset=windows-clang-release
cmake --build --preset=windows-clang-release
```

### Linux (GCC 14)

```bash
# Debug
cmake --preset=linux-gcc-debug
cmake --build --preset=linux-gcc-debug

# Release
cmake --preset=linux-gcc-release
cmake --build --preset=linux-gcc-release
```

### Linux (Clang)

```bash
# Debug
cmake --preset=linux-clang-debug
cmake --build --preset=linux-clang-debug

# Release
cmake --preset=linux-clang-release
cmake --build --preset=linux-clang-release
```

Output: `build/{preset-name}/bin/` (executables), `build/{preset-name}/lib/` (libraries).

### CMake options

| Option | Default | Description |
| ------ | ------- | ----------- |
| `BUILD_TESTS` | `OFF` | Fetch GoogleTest and build the mEn and kEn tests (dev presets set this to `ON`) |
| `BUILD_SANDBOX` | `OFF` | Build the Sandbox demo executable (dev presets set this to `ON`) |
| `KEN_REQUIRE_GL_TESTS` | `OFF` | Fail the GPU tests instead of skipping them without OpenGL 4.5 |
| `MEN_USE_GLM` | `OFF` | Use GLM types instead of native mEn |
| `TRACY_ENABLE` | `OFF` | Fetch the [Tracy](https://github.com/wolfpld/tracy) client and build with profiler instrumentation (on demand: nothing is collected until the profiler connects) |

### Profiling

Configure with `-DTRACY_ENABLE=ON` (preferably on a release preset), start the app, and connect with the Tracy
profiler GUI of the same version as the fetched client (`fetch_tracy` in `cmake/dependencies.cmake`). Instrument code
with the macros in `kEn/core/profile.hpp`; they expand to nothing when the option is off:

| Macro | Effect |
| ----- | ------ |
| `KEN_PROFILE_FUNCTION()` | CPU zone named after the enclosing function |
| `KEN_PROFILE_SCOPE("name")` | CPU zone with a literal name, until the end of the block |
| `KEN_PROFILE_SCOPE_DYNAMIC(c_str)` | CPU zone with a runtime name |
| `KEN_PROFILE_GPU_SCOPE("name")` | GPU timer zone (OpenGL timestamp queries), until the end of the block |
| `KEN_PROFILE_PLOT("name", value)` | Adds a sample to a plot (name must be a string literal) |
| `KEN_PROFILE_FRAME()` | Frame boundary (already called by `Application::run`) |
| `KEN_PROFILE_THREAD("name")` | Names the calling thread |

The engine already instruments:

- frames, event polling, every layer's update / render / ImGui, buffer swaps;
- GPU time of the render and ImGui passes, texture uploads and compute dispatches;
- CPU <-> GPU transfers: buffer uploads and maps, texture uploads, `Framebuffer::read_pixels` (waits for the GPU);
- framebuffer (re)creation, shader and texture loading, blocking file dialogs;
- plots per frame: `Draw calls` and `GPU uploads` (bytes sent to buffers and textures);
- log records of both loggers as profiler messages with their severity (only those passing the logger level: warnings
  and above in release builds).

## Using kEn in an app

Add kEn as a submodule named `kEn`, pinned to a release tag. The root `CMakeLists.txt` of the app repository:

```cmake
cmake_minimum_required(VERSION 3.30)

include(kEn/cmake/ken_app.cmake)
find_repo_version(VERSION IS_STABLE)
project(myapp LANGUAGES CXX C VERSION ${VERSION})
ken_setup_project()

add_subdirectory(kEn)
add_subdirectory(app)
```

and `app/CMakeLists.txt`, next to `src/` and optionally `assets/`, `imgui.ini` and `tests/CMakeLists.txt`:

```cmake
ken_add_app(app)
```

The app is built into `bin/app/` with its assets beside it. One repository can hold several apps: share code between
them with `ken_add_library()` and assets with `SHARED_ASSETS`. All functions are documented in
[cmake/ken_app.cmake](cmake/ken_app.cmake).

`python scripts/build_consumers.py` builds the apps checked out next to kEn against this working copy. Run it before
releasing a change to the public API.

### Your own `main()`

`kEn/core/entry_point.hpp` is optional. Tests, tools and launchers can create applications themselves, one after another:

```cpp
#include <kEn/core/application.hpp>

int main() {
  kEn::Application app({.title = "tool"});
  app.push_layer(std::make_unique<MyLayer>());
  app.run();
}
```

Do not include `kEn.hpp` then, because it includes the entry point. `Application::instance()` and `kEn::device()` may
only be used while the application exists.

### Main loop

`ApplicationSpec::tick_rate` sets how often layers are updated, 60 times per second by default. Tools that are idle most of
the time can set `.frame_mode = kEn::FrameMode::OnDemand`: the application then sleeps until there is input. Everything
else that changes the picture has to ask for a frame with `Application::request_redraw()`:

- an animation, in every `on_update` while it plays;
- a worker thread, when it has a result to show.

Time spent asleep is not simulated.

## Versioning

Versions are `vMAJOR.MINOR.PATCH` tags, and [CHANGELOG.md](CHANGELOG.md) describes them.

- **Patch**: fixes only. Always safe to take.
- **Minor**: new features. Before 1.0 it may also break the API; the changelog then has a **Breaking** section that says
  how to migrate.
- **Major**: from 1.0 on, the only kind of release that breaks the API.

API that is going away is marked `KEN_DEPRECATED("what to use instead")` for at least one minor release before it is
removed. Add changes under **Unreleased** as they are made. A pull request labelled `version/minor` or `version/major`
has to rename that section to the version it releases; CI checks this.

## Tests

Tests use GoogleTest (`BUILD_TESTS=ON`; enabled by default in all dev presets). **mEn** has a full suite; **kEn** has GPU
smoke tests that run without a visible window. They are skipped on machines without OpenGL 4.5, or fail there with
`-DKEN_REQUIRE_GL_TESTS=ON`.

```bash
cmake --preset=windows-msvc-debug
cmake --build --preset=windows-msvc-debug
ctest --test-dir build/windows-msvc-debug

# Or run directly with a GTest filter
./build/windows-msvc-debug/bin/mEn_tests --gtest_filter="Vec3.*"
```

## Architecture

### mEn -- Math Library

Header-only INTERFACE library. Public API: `mEn/src/mEn.hpp`.

- **Vec2/3/4**, **Mat3/4**, **Quat** -- column-major matrices, union-based swizzles (`x/r/s`, `y/g/t`, ...)
- **GLSL-style free functions** -- `dot`, `cross`, `normalize`, `mix`, `clamp`, `perspective`, `lookAt`, `slerp`, and more; all accept scalars and vectors uniformly
- Declarations in `.hpp`, implementations in `*.inl` (included at end of each header)
- Optional GLM interop via `MEN_USE_GLM`

### kEn -- Engine Library

Public API: `<kEn.hpp>`, or single headers such as `<kEn/renderer/device.hpp>`. Entry point: include `<kEn/core/entry_point.hpp>` and implement `create_application()`.

kEn is split into modules. Link `kEn::kEn` for all of them, or only those you need:

| Target | Contents | Uses |
|---|---|---|
| `kEn::base` | Logging, asserts, profiling, events, key codes, `Layer`, `Transform`, utilities | mEn, spdlog |
| `kEn::platform` | `Window`, input | base, GLFW |
| `kEn::dialogs` | File dialogs | base, nfd |
| `kEn::gfx` | `Device`, `RenderContext`, GPU resources, the OpenGL backend | platform, glad, stb, ImGui |
| `kEn::imgui` | `ImguiLayer`, `ImguiFrame` | gfx, ImGuizmo, ImPlot |
| `kEn::app` | `Application`, `LayerStack`, entry point, debug overlay | imgui |
| `kEn::scene` | `GameObject`, components, cameras, lights | gfx |
| `kEn::render` | `SceneRenderer`, `Material` | app, scene |
| `kEn::assets` | `Mesh`, `Model`, `ModelComponent` | render, assimp |

Every module has its own include directory, `kEn/<module>/src`, so including a header of a module that is not linked does not compile.

- **Application** -- singleton; fixed-rate updates, continuous or on-demand frames; owns `LayerStack` + `Window`
- **Layer stack** -- ordered pipeline: `on_attach` -> `on_update` -> `on_render` -> `on_imgui` -> `on_detach`
- **Event system** -- type-erased `EventDispatcher`; events bubble through layers in reverse order; `KEN_BIND_EVENT_HANDLER()` macro for member callbacks
- **Transform** -- hierarchical with dirty-flag caching; world matrix lazily recomputed and propagated to children
- **Device** -- abstract GPU resource factory (`Device::create(Api::OpenGL, ...)`, or `Device::create_headless` without a window); creates buffers, shaders, textures, framebuffers, vertex inputs
- **SceneRenderer** -- one camera and set of lights per instance; `begin_scene` / `submit` / `end_scene`; lights stay until removed; supports point, directional, and spot lights
- **Scene graph** -- `GameObject` static registry (max 8192); parent-child hierarchy; `GameComponent` base for attach/update/render/imgui/event hooks
- **Built-in components** -- `Camera` (base), `OrthographicCamera`, `PerspectiveCamera`, `DynamicCamera`; `FreeLookComponent`, `FreeMoveComponent`, `LookAtComponent`; `ModelComponent`; `PointLight`, `DirectionalLight`, `SpotLight`
- **Asset loading** -- OBJ/FBX via assimp; textures via stb_image; mesh/model types in `scene/assets/`
- **ImGui editors** -- per-type property editors for lights, materials, and models in `imgui/editors/`

## License

See [LICENSE](LICENSE). Third-party license notices are in [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/).
