# Changelog

Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). What a version number promises is described in
[README.md](README.md#versioning).

## [Unreleased]

### Breaking

- `Material` holds any parameters and textures instead of a fixed set. `phong.hpp` names those it had before, and an
  application adds its own in the same way, without changing the engine.
  - `material.diffuse_factor = x` becomes `material.set(phong::kDiffuse, x)`, and likewise for the other members except
    `transparent`. `phong::material()` returns a material with the old default values; `Material{}` is empty.
  - `set_texture(TextureType::Diffuse, t)` becomes `set(phong::kDiffuseMap, t)`. There is one texture per slot;
    `Model` takes the first of each kind and logs a warning if the file has more.
  - In shaders, `uniform material u_Material;` becomes `layout(std140) uniform Material { material u_Material; };`, and
    `u_Material_diffuse[0]` becomes `layout(binding = 0) uniform sampler2D u_DiffuseMap;` with a binding of its own for
    each sampler. `u_Material.diffuse_count > 0` becomes `u_Material.has_diffuse_map`, and `MAX_TEXTURES` is gone.
    Shaders whose `u_Material` is set with `set_uniform()` need no change.
- `Mesh::material` is a `std::shared_ptr<Material>`. Meshes with the same material in the file share it, so a change
  affects all of them; assign a copy to change a single one.

### Added

- `#include "camera"` gives a shader the camera and the ambient colour of the `SceneRenderer`.
- `Shader::find_uniform()`, `texture_slot()`, `uniform_block()` and `id()`, and `RenderContext::device()`.
- The material editor shows every parameter, including those of the application.

### Changed

- Materials and the camera are kept in uniform buffers and uploaded only when they change. Drawing a mesh with three
  textures takes about 0.15 us of CPU time instead of 2.6 us.
- The uniform buffer bindings 12 and 13 belong to the engine.
- `SceneRenderer` and used materials must be destroyed before the `Device`.

### Deprecated

- Shaders that declare `u_V`, `u_P`, `u_VP`, `u_CameraPos` or `u_Ambient` as separate uniforms for `SceneRenderer`. Use
  `#include "camera"`, which needs `#version 420` or newer. A warning names each such shader.

## [0.15.0] - 2027-01-01

### Added

- `Device::files()`, a `VirtualFileSystem` that shaders, textures and models are loaded from. It layers the directories
  that the application mounts, `assets/` next to the executable, and the files built into the engine.
- An application replaces a shader file of the engine by having its own, e.g. `assets/shaders/light.glsl`. If that file
  includes `light.glsl` itself, it gets the engine's, so it can add to it instead of copying it.
- `Device::shaders()`, a `ShaderLibrary` that compiles each shader once and shares it.
- `DebugDraw` draws lines, polylines, axes, traces of moving points and an endless grid. Lines are collected during the
  frame and drawn together.
- `executable_directory()`, `util::path_to_utf8()` and `util::path_from_utf8()`.

### Changed

- Assets are found next to the executable, whatever the working directory is. If both have a file, the one next to the
  executable is used.
- `imgui.ini` is read from and written to the directory of the executable instead of the working directory. Move the
  file to keep a layout, or set `ImGui::GetIO().IniFilename` in a layer to keep it elsewhere.
- A missing shader file throws `std::runtime_error` in every build type.
- A relative shader path cannot leave the assets with `..`. Mount the other directory or use an absolute path.

### Deprecated

- Loading assets from `assets/` in the working directory. It still works when the file is nowhere else, with a warning.
  Put the assets next to the executable, as `ken_add_app()` does, or call `device.files().mount(directory)`.
- `Shader::kShaderPath`: use `Device::files()` with `Shader::kShaderDirectory`.

### Fixed

- Line numbers in GLSL errors were off after `#pragma once` and in the shader files of the engine.
- Textures and models can be loaded from directories with any characters in their name on Windows.
- With `FrameMode::OnDemand` the counters of the debug overlay froze while the application slept. It now draws one frame
  per second when `ApplicationSpec::enable_debug` is set, and `Application::fps()` and `tps()` include the time asleep.
- With `FrameMode::OnDemand` the application fell asleep before ImGui had finished: delayed tooltips did not appear, the
  text cursor did not blink, the view cube stopped half-way and a tab selected from code was not shown. Applications
  need not request frames for these any more. After an event the loop now runs for at least one second.

## [0.14.0] - 2026-12-30

### Added

- `ApplicationSpec::tick_rate` sets the number of updates per second, and `Application::tick_time()` returns their
  duration.
- `ApplicationSpec::frame_mode`: with `FrameMode::OnDemand` the application sleeps until there is an event or a call to
  `Application::request_redraw()`, which any thread may make. The default, `FrameMode::Continuous`, draws all the time.
- `SceneRenderer`: an instance with its own camera, lights and ambient colour. `Renderer::default_instance()` returns the
  one behind the static functions, for code that is only partly migrated.
- `GameObject::submit`, `GameComponent::submit`, `Model::submit` and `Mesh::submit` draw with a given `SceneRenderer`.
- `Model` and `Mesh` can be created on a given `Device`, without an `Application`.
- kEn is split into the targets `kEn::base`, `platform`, `dialogs`, `gfx`, `imgui`, `app`, `scene`, `render` and
  `assets`, so a program can link only what it needs; `kEn::gfx` needs neither assimp nor nfd. `kEn::kEn` still links
  everything, and include paths in code stay the same.
- `Application::services()` keeps objects of any type for as long as the application lives.
- `kEn::input` works without an `Application`, on a window published with `ScopedInstance<Window>`.
- `Device::api()`.

### Changed

- **Breaking:** `ImguiLayer`, `DebugLayer` and `ModelCache` take what they use as constructor arguments. Only affects code
  that creates them itself; `Application` does it for you.
- **Breaking:** `Device::create_imgui_backend()` is replaced by `ImguiBackend::create(device)`.
- **Breaking:** `Application::model_cache()` is removed. Migration: `Model::load()`, or
  `app.services().get_or_create<ModelCache>(app.device())`.
- **Breaking:** `<kEn/core/application.hpp>` no longer includes `<kEn/renderer/renderer.hpp>`. Migration: include it where
  `Renderer` is used.

### Deprecated

- The static functions of `Renderer`. Migration: keep a `SceneRenderer renderer{device.context()}`, call the same
  functions on it, and leave out the context in `begin_scene`.
- `GameObject::render`, `Model::render`, `Mesh::render` and `ModelComponent::render`. Migration: call `submit` with the
  `SceneRenderer` first. Components that override `GameComponent::render` keep working.
- `Application::kTickTime`. Migration: `Application::tick_time()`.
- `kEn/kEn/src` as an include directory. It still has `kEn/core/profile.hpp` and `kEn/core/core.hpp`. Migration: link
  `kEn::base`.

### Fixed

- Pressing the eighth mouse button wrote outside an array.
- `STB_IMAGE_IMPLEMENTATION` is no longer defined for programs that link kEn, where including `<stb_image.h>` defined its
  functions a second time.

## [0.13.0] - 2026-12-29

### Added

- `Device::create_headless()`: a device without a visible window, for tests and offline tools.
- `cmake/ken_app.cmake` for app repositories: `ken_setup_project()`, `ken_add_app()`, `ken_add_library()`.
- `KEN_DEPRECATED(message)` marks API that is about to be removed.
- `scripts/build_consumers.py` builds the apps that use kEn against the working copy.
- `Texture::read_region`, into memory or into a GPU buffer.
- `RenderContext::copy_buffer`, `Fence` and `RenderContext::insert_fence`.
- ImPlot 1.1, with its context owned by `ImguiLayer`.
- `ScopedInstance<T>` gives global access to an object for exactly as long as its owner lives.
- `Renderer::Scope` holds the renderer state, for using `Renderer` without an `Application`.

### Changed

- **Breaking:** `create_application()` returns `std::unique_ptr<Application>`. Migration: return
  `std::make_unique<MyApp>()` instead of `new MyApp()`.
- **Breaking:** `Renderer` functions, including `add_light` and `remove_light`, need a living `Application` or
  `Renderer::Scope`. Migration: release lights that are kept in static variables before the application ends.
- **Breaking:** `ImguiFrame` takes the backend and the window; `ImguiBackend::instance()` is replaced by
  `ImguiLayer::backend()`. Only affects code that runs its own ImGui frame.
- `Model::load()` caches per `Application`, not per process.
- Layers detach last to first, and overlays after them, so every layer can still use ImGui in `on_detach()`.

### Fixed

- The loggers are no longer leaked to survive static destruction.
- Cached models are released before the device, not after it.
- An `Application` can be created after another one was destroyed.

## [0.12.0] - 2026-10-22

### Added

- Tracy profiling: the `TRACY_ENABLE` option and the `KEN_PROFILE_*` macros.
- Compute shaders: `Device::create_compute_shader`, `RenderContext::dispatch_compute`, image binding, memory barriers.
- Cubemaps: `Device::create_cubemap`.
- 3D textures, layered image binding and `Texture::set_region`.
- `Renderer::remove_light`.
- `DynamicCamera`, which switches between perspective and orthographic projection.
- Native file dialogs in `util/file_dialog.hpp`.
- `util::EnumSet`, and `GameObject::from_raw_id`.
- `ImguiLayer::set_block_events` controls whether ImGui input is withheld from the layers below.
- `Window::close`.
- `input::set_cursor_locked`; `FreeLookComponent` locks the cursor instead of warping it, which works on Wayland.
- mEn: double-precision types (`DVec*`, `DMat*`), `length_sq`, `solve` for `Ax = b`, `frustum`.

### Fixed

- Crash on exit, and Ctrl+W not closing the window.
- Compilation on Linux.

[Unreleased]: https://github.com/kubazuch/kEn/compare/v0.15.0...HEAD
[0.15.0]: https://github.com/kubazuch/kEn/compare/v0.14.0...v0.15.0
[0.14.0]: https://github.com/kubazuch/kEn/compare/v0.13.0...v0.14.0
[0.13.0]: https://github.com/kubazuch/kEn/compare/v0.12.0...v0.13.0
[0.12.0]: https://github.com/kubazuch/kEn/compare/v0.11.0...v0.12.0
