#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/framebuffer.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/render_state.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/util/virtual_file_system.hpp>

/** @file
 *  @ingroup ken
 */

struct GLFWwindow;

namespace kEn {

class ShaderLibrary;

/**
 * @brief Abstract GPU device: resource factory and render context provider.
 *
 * Provides the primary entry point for creating all GPU resources (buffers,
 * shaders, textures, framebuffers, vertex inputs) and for accessing the active @ref RenderContext.  Obtain the active
 * device via
 * @c Application::instance().device() or the free function @c kEn::device().
 *
 * Concrete implementations are selected at runtime via @ref create().
 * Currently only @c Api::OpenGL is supported.
 */
class Device {
 public:
  /** @brief Selects the graphics API for the concrete Device implementation. */
  enum class Api : std::uint8_t { OpenGL, D3D11 };

  /**
   * @brief Creates and returns the concrete Device for the given API.
   * @param api           Graphics API to instantiate.
   * @param window        Native window handle used to create the graphics context.
   * @param enable_debug  Request a debug context with validation messages.
   */
  [[nodiscard]] static std::unique_ptr<Device> create(Api api, GLFWwindow* window, bool enable_debug = false);

  /**
   * @brief Creates a Device that renders without a visible window, for tests and offline tools.
   *
   * The device owns its graphics context, which becomes current on the calling thread. Release every resource created
   * from the device before the device itself.
   * @param api           Graphics API to instantiate.
   * @param enable_debug  Request a debug context with validation messages.
   * @return The device, or nullptr when no context can be created on this machine.
   */
  [[nodiscard]] static std::unique_ptr<Device> create_headless(Api api, bool enable_debug = false);

  virtual ~Device() = default;

  /**
   * @brief The files that shaders, textures and models are loaded from.
   *
   * From top to bottom: what the application mounts, the directory @c assets next to the executable, and the files
   * built into the engine. An application therefore replaces an engine file, e.g. "shaders/light.glsl", by having its
   * own. If that file includes its own name, it gets the one it replaces, so it can add to it instead of copying it.
   */
  [[nodiscard]] VirtualFileSystem& files() { return files_; }

  /** @brief Shaders shared between their users; released with the device. */
  [[nodiscard]] virtual ShaderLibrary& shaders() = 0;

  /** @brief Return the graphics API this device was created for. */
  [[nodiscard]] virtual Api api() const noexcept = 0;

  /** @brief Present the back buffer to the screen (swap chain flip). */
  virtual void swap_buffers() = 0;

  /** @brief Return the active @ref RenderContext for this device. */
  [[nodiscard]] virtual RenderContext& context() = 0;

  /**
   * @brief Allocate an immutable or default-usage GPU buffer.
   * @param desc  Size, usage, and bind flags.
   * @param data  Optional initial data pointer; pass `nullptr` to leave uninitialized.
   */
  [[nodiscard]] virtual std::shared_ptr<Buffer> create_buffer(const BufferDesc& desc, const void* data) = 0;

  /** @brief Convenience overload that allocates with no initial data. */
  [[nodiscard]] std::shared_ptr<Buffer> create_buffer(const BufferDesc& desc) { return create_buffer(desc, nullptr); }

  /**
   * @brief Allocate a CPU-writable (dynamic or staging) GPU buffer.
   * @param desc  Size, usage, and bind flags.
   * @param data  Optional initial data pointer; pass `nullptr` to leave uninitialized.
   */
  [[nodiscard]] virtual std::shared_ptr<MutableBuffer> create_mutable_buffer(const BufferDesc& desc,
                                                                             const void* data) = 0;

  /** @brief Convenience overload that allocates with no initial data. */
  [[nodiscard]] std::shared_ptr<MutableBuffer> create_mutable_buffer(const BufferDesc& desc) {
    return create_mutable_buffer(desc, nullptr);
  }

  /**
   * @brief Wrap an existing @ref Buffer as a uniform buffer binding view.
   * @param buffer  Buffer created with the @c BufferBind::Uniform flag.
   */
  [[nodiscard]] virtual std::shared_ptr<UniformBuffer> create_uniform_buffer(std::shared_ptr<Buffer> buffer) = 0;

  /**
   * @brief Wrap an existing @ref Buffer as a shader storage buffer binding view.
   * @param buffer  Buffer created with the @c BufferBind::Storage flag.
   */
  [[nodiscard]] virtual std::shared_ptr<ShaderStorageBuffer> create_shader_storage_buffer(
      std::shared_ptr<Buffer> buffer) = 0;

  /**
   * @brief Compile and link a shader from in-memory GLSL vertex/fragment source.
   * @param name          Debug name used in logs.
   * @param vertex_src    Vertex shader GLSL source.
   * @param fragment_src  Fragment shader GLSL source.
   */
  [[nodiscard]] virtual std::shared_ptr<Shader> create_shader(std::string_view name, std::string_view vertex_src,
                                                              std::string_view fragment_src) = 0;

  /**
   * @brief Load, preprocess, and link a shader set from @ref files().
   * @param path    Path without extension, relative to @c Shader::kShaderDirectory.
   * @param config  Optional extra stages (geometry, tessellation) to enable.
   * @throws std::runtime_error if a file does not exist or a stage does not compile.
   */
  [[nodiscard]] virtual std::shared_ptr<Shader> create_shader(const std::filesystem::path& path,
                                                              ShaderConfig config) = 0;

  /** @brief Convenience overload with default @ref ShaderConfig (vertex + fragment only). */
  [[nodiscard]] std::shared_ptr<Shader> create_shader(const std::filesystem::path& path) {
    return create_shader(path, {});
  }

  /**
   * @brief Load and link a compute-only shader program from @ref files().
   * @param path  Path without extension, relative to @c Shader::kShaderDirectory; the @c .comp file is loaded.
   * @throws std::runtime_error if the file does not exist or does not compile.
   *
   * The resulting @ref Shader is a compute program: bind it with
   * @ref RenderContext::set_shader and launch it with @ref RenderContext::dispatch_compute.
   */
  [[nodiscard]] virtual std::shared_ptr<Shader> create_compute_shader(const std::filesystem::path& path) = 0;

  /**
   * @brief Allocate a GPU texture from a descriptor.
   * @param desc     Texture dimensions, format, mip levels, and kind.
   * @param sampler  Sampling parameters applied to the texture.
   */
  [[nodiscard]] virtual std::shared_ptr<Texture> create_texture(const TextureDesc& desc,
                                                                const SamplerDesc& sampler) = 0;

  /** @brief Convenience overload with default sampler parameters. */
  [[nodiscard]] std::shared_ptr<Texture> create_texture(const TextureDesc& desc) { return create_texture(desc, {}); }

  /**
   * @brief Load a texture from an image file, returning a cached shared instance.
   * @param path       Path in @ref files() or on the disk, see VirtualFileSystem::disk_path().
   * @param sampler    Sampling parameters.
   * @param format     Desired pixel format (default @c TextureFormat::RGBA8).
   * @param mip_levels Number of mip levels to generate; pass @c kFullMipChain for a full chain.
   * @note Repeated calls with the same @p path return the same cached object.
   */
  // TODO(kuzu): move towards central asset manager
  [[nodiscard]] virtual std::shared_ptr<Texture> create_texture(const std::filesystem::path& path,
                                                                const SamplerDesc& sampler, TextureFormat format,
                                                                std::uint32_t mip_levels) = 0;

  /** @brief Convenience overload with default sampler, RGBA8 format, and a full mip chain. */
  [[nodiscard]] std::shared_ptr<Texture> create_texture(const std::filesystem::path& path,
                                                        const SamplerDesc& sampler = {},
                                                        TextureFormat format       = TextureFormat::RGBA8) {
    return create_texture(path, sampler, format, kFullMipChain);
  }

  /**
   * @brief Load a cube-map texture from six face images.
   * @param faces      Face images in the order +X, -X, +Y, -Y, +Z, -Z, given as for @ref create_texture(). All faces
   *                   must share one square size.
   * @param sampler    Sampling parameters.
   * @param format     Desired pixel format (default @c TextureFormat::RGBA8).
   * @param mip_levels Number of mip levels to generate; pass @c kFullMipChain for a full chain.
   */
  [[nodiscard]] virtual std::shared_ptr<Texture> create_cubemap(const std::array<std::filesystem::path, 6>& faces,
                                                                const SamplerDesc& sampler, TextureFormat format,
                                                                std::uint32_t mip_levels) = 0;

  /** @brief Convenience overload with default sampler, RGBA8 format, and a full mip chain. */
  [[nodiscard]] std::shared_ptr<Texture> create_cubemap(const std::array<std::filesystem::path, 6>& faces,
                                                        const SamplerDesc& sampler = {},
                                                        TextureFormat format       = TextureFormat::RGBA8) {
    return create_cubemap(faces, sampler, format, kFullMipChain);
  }

  /** @brief Create a new @ref VertexInput (VAO abstraction) for this device. */
  [[nodiscard]] virtual std::unique_ptr<VertexInput> create_vertex_input() = 0;

  /**
   * @brief Allocate an off-screen render target matching @p spec.
   * @param spec  Dimensions, sample count, and attachment descriptions.
   */
  [[nodiscard]] virtual std::shared_ptr<Framebuffer> create_framebuffer(const FramebufferSpec& spec) = 0;

  /**
   * @brief Compile a depth/stencil state object from a descriptor.
   * @param desc  Pipeline state parameters.
   */
  [[nodiscard]] virtual std::shared_ptr<DepthState> create_depth_state(const DepthStateDesc& desc) = 0;

  /** @brief Convenience overload using default @ref DepthStateDesc. */
  [[nodiscard]] std::shared_ptr<DepthState> create_depth_state() { return create_depth_state({}); }

  /**
   * @brief Compile a blend state object from a descriptor.
   * @param desc  Pipeline state parameters.
   */
  [[nodiscard]] virtual std::shared_ptr<BlendState> create_blend_state(const BlendStateDesc& desc) = 0;

  /** @brief Convenience overload using default @ref BlendStateDesc. */
  [[nodiscard]] std::shared_ptr<BlendState> create_blend_state() { return create_blend_state({}); }

  /**
   * @brief Compile a rasterizer state object from a descriptor.
   * @param desc  Pipeline state parameters.
   */
  [[nodiscard]] virtual std::shared_ptr<RasterState> create_raster_state(const RasterStateDesc& desc) = 0;

  /** @brief Convenience overload using default @ref RasterStateDesc. */
  [[nodiscard]] std::shared_ptr<RasterState> create_raster_state() { return create_raster_state({}); }

 protected:
  /** @param engine_files  Files that the backend loads by path; they must outlive the device. */
  explicit Device(std::span<const EmbeddedFile> engine_files);

 private:
  VirtualFileSystem files_;
};

}  // namespace kEn
