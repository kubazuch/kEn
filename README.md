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

```bash
cmake --preset=windows-msvc-debug
cmake --build --preset=windows-msvc-debug
ctest --test-dir build/windows-msvc-debug
```

Presets are named `{windows-msvc,windows-clang,linux-gcc,linux-clang}-{debug,release}`. They build the tests and the
Sandbox into `build/{preset-name}/bin/`.

### CMake options

| Option | Default | Description |
| ------ | ------- | ----------- |
| `BUILD_TESTS` | `OFF` | Fetch GoogleTest and build the mEn and kEn tests (dev presets set this to `ON`) |
| `BUILD_SANDBOX` | `OFF` | Build the Sandbox demo executable (dev presets set this to `ON`) |
| `KEN_REQUIRE_GL_TESTS` | `OFF` | Fail the GPU tests instead of skipping them without OpenGL 4.5 |
| `MEN_USE_GLM` | `OFF` | Use GLM types instead of native mEn |
| `TRACY_ENABLE` | `OFF` | Fetch the [Tracy](https://github.com/wolfpld/tracy) client and build with profiler instrumentation, see `kEn/core/profile.hpp` |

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

All functions are documented in [cmake/ken_app.cmake](cmake/ken_app.cmake), and the engine itself in the
[API documentation](https://kubazuch.github.io/kEn/). [Sandbox](Sandbox) is a complete example.

## Versioning

Versions are `vMAJOR.MINOR.PATCH` tags, and [CHANGELOG.md](CHANGELOG.md) describes them.

- **Patch**: fixes only. Always safe to take.
- **Minor**: new features. Before 1.0 it may also break the API; the changelog then has a **Breaking** section that says
  how to migrate.
- **Major**: from 1.0 on, the only kind of release that breaks the API.

Deprecated API stays for at least one minor release before it is removed.

## Engine modules

Link `kEn::kEn` for everything, or only the parts you need:

| Target | Contents | Uses |
|---|---|---|
| `kEn::base` | Logging, asserts, profiling, events, key codes, `Layer`, `Transform`, `VirtualFileSystem`, utilities | mEn, spdlog |
| `kEn::platform` | `Window`, input | base, GLFW |
| `kEn::dialogs` | File dialogs | base, nfd |
| `kEn::gfx` | `Device`, `RenderContext`, GPU resources, the OpenGL backend | platform, glad, stb, ImGui |
| `kEn::imgui` | `ImguiLayer`, `ImguiFrame` | gfx, ImGuizmo, ImPlot |
| `kEn::app` | `Application`, `LayerStack`, entry point, debug overlay | imgui |
| `kEn::scene` | `GameObject`, components, cameras, lights | gfx |
| `kEn::render` | `SceneRenderer`, `Material` | app, scene |
| `kEn::assets` | `Mesh`, `Model`, `ModelComponent` | render, assimp |

## License

See [LICENSE](LICENSE). Third-party license notices are in [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/).
