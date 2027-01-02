#include "scene_renderer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string_view>

#include <mEn/fwd.hpp>

#include <kEn/core/assert.hpp>
#include <kEn/core/log.hpp>
#include <kEn/core/transform.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/scene/components/camera.hpp>
#include <kEn/scene/components/light.hpp>

namespace kEn {

namespace {

constexpr std::array<std::string_view, 5> kCameraUniforms = {"u_V", "u_P", "u_VP", "u_CameraPos", "u_Ambient"};

// The oldest entry goes, so those of destroyed shaders do not pile up
constexpr std::size_t kMaxShaders = 256;

void load_lights(Shader& shader, std::string_view count_name, std::string_view array_name, const auto& lights) {
  shader.set_uniform(count_name, static_cast<int>(lights.size()));
  std::size_t i = 0;
  for (const auto* light : lights) {
    light->load(std::format("{}[{}]", array_name, i++), shader);
  }
}

void draw(RenderContext& context, const VertexInput& vertex_input, RenderMode mode) {
  if (vertex_input.index_buffer()) {
    context.draw_indexed(vertex_input.element_count(), 0, 0, mode);
  } else {
    context.draw(vertex_input.element_count(), 0, mode);
  }
}

}  // namespace

RenderContext& SceneRenderer::context() const {
  KEN_CORE_ASSERT(context_ != nullptr, "The renderer has no context before begin_scene()");
  return *context_;
}

void SceneRenderer::set_context(RenderContext& context) {
  if (context_ != &context) {
    context_ = &context;
    camera_data_.reset();
    camera_buffer_.reset();
    camera_changed_ = true;
  }
}

void SceneRenderer::begin_scene(const Camera& camera) {
  camera_         = {.view            = camera.view_matrix(),
                     .projection      = camera.projection_matrix(),
                     .view_projection = camera.view_projection_matrix(),
                     .position        = camera.transform().world_pos(),
                     .ambient         = camera_.ambient};
  has_camera_     = true;
  camera_changed_ = true;
}

void SceneRenderer::begin_scene(const mEn::Vec3& camera_pos, const mEn::Mat4& view, const mEn::Mat4& projection) {
  camera_         = {.view            = view,
                     .projection      = projection,
                     .view_projection = projection * view,
                     .position        = camera_pos,
                     .ambient         = camera_.ambient};
  has_camera_     = true;
  camera_changed_ = true;
}

void SceneRenderer::upload_camera() {
  static_assert(
      offsetof(CameraBlock, position) == 192 && offsetof(CameraBlock, ambient) == 208 && sizeof(CameraBlock) == 224,
      "must match camera.glsl");
  if (!camera_data_) {
    Device& device = context().device();
    camera_data_   = device.create_mutable_buffer(
        {.size = sizeof(CameraBlock), .usage = BufferUsage::Dynamic, .bind_flags = BufferBind::Uniform});
    camera_buffer_ = device.create_uniform_buffer(camera_data_->underlying_buffer());
  }
  camera_data_->set_data(&camera_, sizeof(CameraBlock));
  camera_changed_ = false;
}

const SceneRenderer::ShaderInfo& SceneRenderer::info(const Shader& shader) {
  if (const auto it = std::ranges::find(shaders_, shader.id(), &ShaderInfo::shader); it != shaders_.end()) {
    return *it;
  }

  const bool has_plain_camera = std::ranges::any_of(
      kCameraUniforms, [&](std::string_view name) { return shader.find_uniform(name) != UniformLocation::None; });
  if (has_plain_camera) {
    KEN_CORE_WARN("Shader '{}' declares the camera as separate uniforms, which is deprecated: use #include \"camera\"",
                  shader.name());
  }
  if (shaders_.size() == kMaxShaders) {
    shaders_.erase(shaders_.begin());
  }
  shaders_.push_back(
      {.shader = shader.id(), .model = shader.find_uniform("u_M"), .has_plain_camera = has_plain_camera});
  return shaders_.back();
}

void SceneRenderer::prepare(Shader& shader) const {
  load_lights(shader, "u_PointCount", "u_PointLights", point_lights_);
  load_lights(shader, "u_DirectionalCount", "u_DirectionalLights", directional_lights_);
  load_lights(shader, "u_SpotCount", "u_SpotLights", spot_lights_);
}

RenderContext& SceneRenderer::bind(Shader& shader, const VertexInput& vertex_input, const Transform* transform) {
  KEN_CORE_ASSERT(has_camera_, "Geometry submitted before begin_scene()");
  if (camera_changed_) {
    upload_camera();
  }

  const ShaderInfo& shader_info = info(shader);
  if (shader_info.has_plain_camera) {
    shader.set_uniform(shader.find_uniform("u_V"), camera_.view);
    shader.set_uniform(shader.find_uniform("u_P"), camera_.projection);
    shader.set_uniform(shader.find_uniform("u_VP"), camera_.view_projection);
    shader.set_uniform(shader.find_uniform("u_CameraPos"), camera_.position);
    shader.set_uniform(shader.find_uniform("u_Ambient"), camera_.ambient);
  }
  if (transform != nullptr) {
    shader.set_uniform(shader_info.model, transform->local_to_world_matrix());
  }

  auto& ctx = context();
  ctx.bind_uniform_buffer(kCameraBinding, ShaderStage::Vertex, *camera_buffer_);
  ctx.set_shader(shader);
  ctx.set_vertex_input(vertex_input);
  return ctx;
}

void SceneRenderer::submit(Shader& shader, const VertexInput& vertex_input, RenderMode mode) {
  draw(bind(shader, vertex_input, nullptr), vertex_input, mode);
}

void SceneRenderer::submit(Shader& shader, const VertexInput& vertex_input, const Transform& transform,
                           RenderMode mode) {
  draw(bind(shader, vertex_input, &transform), vertex_input, mode);
}

void SceneRenderer::submit_instanced(Shader& shader, const VertexInput& vertex_input, std::size_t instance_count,
                                     RenderMode mode) {
  auto& ctx = bind(shader, vertex_input, nullptr);
  if (vertex_input.index_buffer()) {
    ctx.draw_indexed_instanced(vertex_input.element_count(), instance_count, 0, 0, 0, mode);
  } else {
    ctx.draw_instanced(vertex_input.element_count(), instance_count, 0, 0, mode);
  }
}

void SceneRenderer::submit_tessellated(Shader& shader, const VertexInput& vertex_input, std::size_t patch_vertex_count,
                                       const Transform& transform) {
  auto& ctx = bind(shader, vertex_input, &transform);
  ctx.set_tessellation_patch_vertices(patch_vertex_count);
  draw(ctx, vertex_input, RenderMode::Patches);
}

}  // namespace kEn
