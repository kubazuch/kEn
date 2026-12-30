# Changelog

Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). What a version number promises is described in
[README.md](README.md#versioning).

## [Unreleased]

### Added

- `ApplicationSpec::tick_rate` sets the number of updates per second, and `Application::tick_time()` returns their
  duration.
- `ApplicationSpec::frame_mode`: with `FrameMode::OnDemand` the application sleeps until there is an event or a call to
  `Application::request_redraw()`, which any thread may make. The default, `FrameMode::Continuous`, draws all the time.
- `SceneRenderer`: an instance with its own camera, lights and ambient colour. `Renderer::default_instance()` returns the
  one behind the static functions, for code that is only partly migrated.
- `GameObject::submit`, `GameComponent::submit`, `Model::submit` and `Mesh::submit` draw with a given `SceneRenderer`.
- `Model` and `Mesh` can be created on a given `Device`, without an `Application`.

### Changed

- **Breaking:** `ImguiLayer`, `DebugLayer` and `ModelCache` take what they use as constructor arguments. Only affects code
  that creates them itself; `Application` does it for you.

### Deprecated

- The static functions of `Renderer`. Migration: keep a `SceneRenderer renderer{device.context()}`, call the same
  functions on it, and leave out the context in `begin_scene`.
- `GameObject::render`, `Model::render`, `Mesh::render` and `ModelComponent::render`. Migration: call `submit` with the
  `SceneRenderer` first. Components that override `GameComponent::render` keep working.
- `Application::kTickTime`. Migration: `Application::tick_time()`.

### Fixed

- Pressing the eighth mouse button wrote outside an array.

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

[Unreleased]: https://github.com/kubazuch/kEn/compare/v0.13.0...HEAD
[0.13.0]: https://github.com/kubazuch/kEn/compare/v0.12.0...v0.13.0
[0.12.0]: https://github.com/kubazuch/kEn/compare/v0.11.0...v0.12.0
