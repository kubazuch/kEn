#include "scene_renderer.hpp"

#include <cstddef>
#include <format>
#include <string_view>

#include <mEn/fwd.hpp>

#include <kEn/core/assert.hpp>
#include <kEn/core/transform.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/scene/components/camera.hpp>
#include <kEn/scene/components/light.hpp>

namespace kEn {

namespace {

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

void SceneRenderer::begin_scene(const Camera& camera) {
  view_            = camera.view_matrix();
  projection_      = camera.projection_matrix();
  view_projection_ = camera.view_projection_matrix();
  camera_pos_      = camera.transform().world_pos();
  has_camera_      = true;
}

void SceneRenderer::begin_scene(const mEn::Vec3& camera_pos, const mEn::Mat4& view, const mEn::Mat4& projection) {
  view_            = view;
  projection_      = projection;
  view_projection_ = projection * view;
  camera_pos_      = camera_pos;
  has_camera_      = true;
}

void SceneRenderer::prepare(Shader& shader) const {
  load_lights(shader, "u_PointCount", "u_PointLights", point_lights_);
  load_lights(shader, "u_DirectionalCount", "u_DirectionalLights", directional_lights_);
  load_lights(shader, "u_SpotCount", "u_SpotLights", spot_lights_);
}

RenderContext& SceneRenderer::bind(Shader& shader, const VertexInput& vertex_input) const {
  KEN_CORE_ASSERT(has_camera_, "Geometry submitted before begin_scene()");
  shader.set_uniform("u_V", view_);
  shader.set_uniform("u_P", projection_);
  shader.set_uniform("u_VP", view_projection_);
  shader.set_uniform("u_CameraPos", camera_pos_);
  shader.set_uniform("u_Ambient", ambient_);

  auto& ctx = context();
  ctx.set_shader(shader);
  ctx.set_vertex_input(vertex_input);
  return ctx;
}

void SceneRenderer::submit(Shader& shader, const VertexInput& vertex_input, RenderMode mode) {
  draw(bind(shader, vertex_input), vertex_input, mode);
}

void SceneRenderer::submit(Shader& shader, const VertexInput& vertex_input, const Transform& transform,
                           RenderMode mode) {
  shader.set_uniform("u_M", transform.local_to_world_matrix());
  draw(bind(shader, vertex_input), vertex_input, mode);
}

void SceneRenderer::submit_instanced(Shader& shader, const VertexInput& vertex_input, std::size_t instance_count,
                                     RenderMode mode) {
  auto& ctx = bind(shader, vertex_input);
  if (vertex_input.index_buffer()) {
    ctx.draw_indexed_instanced(vertex_input.element_count(), instance_count, 0, 0, 0, mode);
  } else {
    ctx.draw_instanced(vertex_input.element_count(), instance_count, 0, 0, mode);
  }
}

void SceneRenderer::submit_tessellated(Shader& shader, const VertexInput& vertex_input, std::size_t patch_vertex_count,
                                       const Transform& transform) {
  shader.set_uniform("u_M", transform.local_to_world_matrix());
  auto& ctx = bind(shader, vertex_input);
  ctx.set_tessellation_patch_vertices(patch_vertex_count);
  draw(ctx, vertex_input, RenderMode::Patches);
}

}  // namespace kEn
