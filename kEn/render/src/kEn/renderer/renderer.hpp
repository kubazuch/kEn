#pragma once

/** @file
 *  @brief The static interface to a process-wide SceneRenderer.
 *  @ingroup ken
 */

#include <cstddef>

#include <mEn.hpp>
#include <mEn/vec3.hpp>

#include <kEn/core/core.hpp>
#include <kEn/core/scoped_instance.hpp>
#include <kEn/core/transform.hpp>
#include <kEn/renderer/framebuffer.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/scene/components/camera.hpp>
#include <kEn/scene/components/light.hpp>

namespace kEn {

/**
 * @brief Static functions that forward to one SceneRenderer shared by the whole process.
 *
 * Create a SceneRenderer instead. Code that is only partly migrated can pass default_instance() to functions that take
 * a SceneRenderer, so that both parts share the camera and the lights.
 */
class Renderer {
 public:
  /**
   * @brief Returns the renderer behind the static functions.
   *
   * Without a @ref Scope, creates one that lives as long as the Application, which must exist then; asserted.
   */
  [[nodiscard]] static SceneRenderer& default_instance();

  /** @brief Starts a frame drawn through @p ctx; see SceneRenderer::begin_scene(). */
  KEN_DEPRECATED("use a SceneRenderer") static void begin_scene(const Camera& camera, RenderContext& ctx);
  /** @copydoc begin_scene(const Camera&, RenderContext&) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void begin_scene(const mEn::Vec3& camera_pos, const mEn::Mat4& view, const mEn::Mat4& projection,
                          RenderContext& ctx);

  /** @brief See SceneRenderer::end_scene(). */
  KEN_DEPRECATED("use a SceneRenderer") static void end_scene() { default_instance().end_scene(); }

  /** @brief See SceneRenderer::add_light(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void add_light(const PointLight& light) { default_instance().add_light(light); }
  /** @copydoc add_light(const PointLight&) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void add_light(const DirectionalLight& light) { default_instance().add_light(light); }
  /** @copydoc add_light(const PointLight&) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void add_light(const SpotLight& light) { default_instance().add_light(light); }

  /** @brief See SceneRenderer::remove_light(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void remove_light(const PointLight& light) { default_instance().remove_light(light); }
  /** @copydoc remove_light(const PointLight&) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void remove_light(const DirectionalLight& light) { default_instance().remove_light(light); }
  /** @copydoc remove_light(const PointLight&) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void remove_light(const SpotLight& light) { default_instance().remove_light(light); }

  /** @brief See SceneRenderer::set_ambient(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void set_ambient(const mEn::Vec3& ambient) { default_instance().set_ambient(ambient); }

  /** @brief See SceneRenderer::prepare(). */
  KEN_DEPRECATED("use a SceneRenderer") static void prepare(Shader& shader) { default_instance().prepare(shader); }

  /** @brief Redirects rendering to @p fb. Asserts that begin_scene() was called before. */
  KEN_DEPRECATED("use RenderContext::set_render_target()")
  static void set_render_target(Framebuffer& fb) { default_instance().context().set_render_target(fb); }
  /** @brief Redirects rendering to the window. Asserts that begin_scene() was called before. */
  KEN_DEPRECATED("use RenderContext::bind_default_framebuffer()")
  static void bind_default_render_target() { default_instance().context().bind_default_framebuffer(); }

  /** @brief See SceneRenderer::submit(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void submit(Shader& shader, const VertexInput& vertex_input, RenderMode mode = RenderMode::Triangles) {
    default_instance().submit(shader, vertex_input, mode);
  }
  /** @copydoc submit(Shader&, const VertexInput&, RenderMode) */
  KEN_DEPRECATED("use a SceneRenderer")
  static void submit(Shader& shader, const VertexInput& vertex_input, const Transform& transform,
                     RenderMode mode = RenderMode::Triangles) {
    default_instance().submit(shader, vertex_input, transform, mode);
  }
  /** @brief See SceneRenderer::submit_instanced(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void submit_instanced(Shader& shader, const VertexInput& vertex_input, std::size_t instance_count,
                               RenderMode mode = RenderMode::Triangles) {
    default_instance().submit_instanced(shader, vertex_input, instance_count, mode);
  }
  /** @brief See SceneRenderer::submit_tessellated(). */
  KEN_DEPRECATED("use a SceneRenderer")
  static void submit_tessellated(Shader& shader, const VertexInput& vertex_input, std::size_t patch_vertex_count,
                                 const Transform& transform) {
    default_instance().submit_tessellated(shader, vertex_input, patch_vertex_count, transform);
  }

  /**
   * @brief Owns the default instance, which may only be used while a Scope exists.
   *
   * Create one only to use the static functions without an Application; with one, it is created on first use.
   */
  class Scope final {
   public:
    Scope() : instance_(*this) {}
    ~Scope() = default;
    DELETE_COPY_MOVE(Scope);

   private:
    friend class Renderer;

    SceneRenderer renderer_;
    ScopedInstance<Scope> instance_;
  };
};

}  // namespace kEn
