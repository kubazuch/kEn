# kEn

[![CI](https://github.com/kubazuch/kEn/actions/workflows/ci.yml/badge.svg?branch=main&event=push)](https://github.com/kubazuch/kEn/actions/workflows/ci.yml)
[![Build](https://github.com/kubazuch/kEn/actions/workflows/release.yml/badge.svg?branch=main&event=push)](https://github.com/kubazuch/kEn/actions/workflows/release.yml)

A 3D game engine written in C++23 for self-education, featuring a custom math library, OpenGL 4.6 renderer, ECS-like scene graph, and an event system.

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
| `BUILD_TESTS` | `OFF` | Fetch GoogleTest and build mEn unit tests (dev presets set this to `ON`) |
| `BUILD_SANDBOX` | `OFF` | Build the Sandbox demo executable (dev presets set this to `ON`) |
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

## Tests

Only **mEn** has a test suite. Tests use GoogleTest (`BUILD_TESTS=ON`; enabled by default in all dev presets).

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

Public API: `kEn/src/kEn.hpp`. Entry point: include `kEn/src/kEn/core/entry_point.hpp` and implement `create_application()`.

- **Application** -- singleton; fixed 60 TPS loop; owns `LayerStack` + `Window`
- **Layer stack** -- ordered pipeline: `on_attach` -> `on_update` -> `on_render` -> `on_imgui` -> `on_detach`
- **Event system** -- type-erased `EventDispatcher`; events bubble through layers in reverse order; `KEN_BIND_EVENT_HANDLER()` macro for member callbacks
- **Transform** -- hierarchical with dirty-flag caching; world matrix lazily recomputed and propagated to children
- **Device** -- abstract GPU resource factory (`Device::create(Api::OpenGL, ...)`); creates buffers, shaders, textures, framebuffers, vertex inputs, and the ImGui backend
- **Renderer** -- static scene facade; `begin_scene` / `submit` / `end_scene`; manages persistent lights and camera matrices; supports point, directional, and spot lights
- **Scene graph** -- `GameObject` static registry (max 6400); parent-child hierarchy; `GameComponent` base for attach/update/render/imgui/event hooks
- **Built-in components** -- `Camera` (base), `OrthographicCamera`, `PerspectiveCamera`; `FreeLookComponent`, `FreeMoveComponent`, `LookAtComponent`; `ModelComponent`; `PointLight`, `DirectionalLight`, `SpotLight`
- **Asset loading** -- OBJ/FBX via assimp; textures via stb_image; mesh/model types in `scene/assets/`
- **ImGui editors** -- per-type property editors for lights, materials, and models in `imgui/editors/`

## License

See [LICENSE](LICENSE). Third-party license notices are in [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/).
