#include "renderer.hpp"

#include <mEn/fwd.hpp>

#include <kEn/core/application.hpp>
#include <kEn/core/scoped_instance.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/scene/components/camera.hpp>

namespace kEn {

SceneRenderer& Renderer::default_instance() {
  if (!ScopedInstance<Scope>::exists()) {
    Application::instance().services().get_or_create<Scope>();
  }
  return ScopedInstance<Scope>::get().renderer_;
}

void Renderer::begin_scene(const Camera& camera, RenderContext& ctx) {
  auto& renderer    = default_instance();
  renderer.context_ = &ctx;
  renderer.begin_scene(camera);
}

void Renderer::begin_scene(const mEn::Vec3& camera_pos, const mEn::Mat4& view, const mEn::Mat4& projection,
                           RenderContext& ctx) {
  auto& renderer    = default_instance();
  renderer.context_ = &ctx;
  renderer.begin_scene(camera_pos, view, projection);
}

}  // namespace kEn
