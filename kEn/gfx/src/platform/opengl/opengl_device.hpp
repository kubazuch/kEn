#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <unordered_map>

#include <kEn/renderer/device.hpp>
#include <kEn/renderer/shader_library.hpp>

#include "opengl_headless_window.hpp"
#include "opengl_render_context.hpp"
#include "opengl_swap_chain.hpp"

namespace kEn {

class OpenglDevice final : public Device {
 public:
  OpenglDevice(GLFWwindow* window, bool enable_debug);
  /** @brief Takes over a headless window whose context was created successfully. */
  OpenglDevice(std::unique_ptr<OpenglHeadlessWindow> window, bool enable_debug);

  Api api() const noexcept override { return Api::OpenGL; }

  void swap_buffers() override;
  RenderContext& context() override { return render_context_; }
  ShaderLibrary& shaders() override { return shaders_; }

  std::shared_ptr<Buffer> create_buffer(const BufferDesc& desc, const void* data) override;
  std::shared_ptr<MutableBuffer> create_mutable_buffer(const BufferDesc& desc, const void* data) override;
  std::shared_ptr<UniformBuffer> create_uniform_buffer(std::shared_ptr<Buffer> buffer) override;
  std::shared_ptr<ShaderStorageBuffer> create_shader_storage_buffer(std::shared_ptr<Buffer> buffer) override;

  std::shared_ptr<Shader> create_shader(std::string_view, std::string_view, std::string_view) override;
  std::shared_ptr<Shader> create_shader(const std::filesystem::path&, ShaderConfig) override;
  std::shared_ptr<Shader> create_compute_shader(const std::filesystem::path&) override;

  std::shared_ptr<Texture> create_texture(const TextureDesc&, const SamplerDesc&) override;
  std::shared_ptr<Texture> create_texture(const std::filesystem::path&, const SamplerDesc&, TextureFormat,
                                          std::uint32_t mip_levels) override;
  std::shared_ptr<Texture> create_cubemap(const std::array<std::filesystem::path, 6>&, const SamplerDesc&,
                                          TextureFormat, std::uint32_t mip_levels) override;

  std::unique_ptr<VertexInput> create_vertex_input() override;
  std::shared_ptr<Framebuffer> create_framebuffer(const FramebufferSpec&) override;

  std::shared_ptr<DepthState> create_depth_state(const DepthStateDesc& desc) override;
  std::shared_ptr<BlendState> create_blend_state(const BlendStateDesc& desc) override;
  std::shared_ptr<RasterState> create_raster_state(const RasterStateDesc& desc) override;

 private:
  std::unique_ptr<OpenglHeadlessWindow> headless_window_;  // first: its context must outlive the resources below
  OpenglSwapChain swap_chain_;
  OpenglRenderContext render_context_{*this};
  std::unordered_map<std::filesystem::path, std::shared_ptr<Texture>> loaded_textures_;
  ShaderLibrary shaders_{*this};
};

}  // namespace kEn
