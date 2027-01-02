#pragma once

/**
 * @file scene_renderer.hpp
 * @brief Submission of geometry with a camera and a set of lights.
 * @ingroup ken
 */

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <mEn/mat4.hpp>
#include <mEn/vec3.hpp>

#include <kEn/core/core.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>

namespace kEn {

class Camera;
class DirectionalLight;
class PointLight;
struct MutableBuffer;
class SpotLight;
class Transform;
struct UniformBuffer;
class VertexInput;

/**
 * @brief Draws geometry with a camera, a set of lights and an ambient colour.
 *
 * Every instance has its own camera and lights, so several views can be drawn independently, also interleaved. The
 * camera is set for each frame, while the lights and the ambient colour stay until they are changed. Expected calls per
 * frame: `begin_scene -> [prepare] -> submit* -> end_scene`.
 *
 * Shaders get the camera and the ambient colour with `#include "camera"`, and a transform as `uniform mat4 u_M`.
 * Declaring the camera as separate uniforms is deprecated.
 *
 * A renderer must be destroyed before the device of its context.
 */
class SceneRenderer final {
 public:
  /** @brief Creates a renderer without lights that draws through @p context, which must outlive it. */
  explicit SceneRenderer(RenderContext& context) : context_(&context) {}
  ~SceneRenderer() = default;
  DELETE_COPY_MOVE(SceneRenderer);

  static constexpr std::uint32_t kCameraBinding = 12;  // reserved

  /** @brief Returns the context this renderer draws through. */
  [[nodiscard]] RenderContext& context() const;

  /** @brief Starts a frame seen from @p camera, whose current matrices and position are copied. */
  void begin_scene(const Camera& camera);

  /** @brief Starts a frame with explicit camera matrices. */
  void begin_scene(const mEn::Vec3& camera_pos, const mEn::Mat4& view, const mEn::Mat4& projection);

  /** @brief Ends the frame. Lights and the ambient colour are kept. */
  void end_scene() {}

  /** @brief Adds a light, which must be removed before it is destroyed. Add it once, not every frame. */
  void add_light(const PointLight& light) { point_lights_.push_back(&light); }
  /** @copydoc add_light(const PointLight&) */
  void add_light(const DirectionalLight& light) { directional_lights_.push_back(&light); }
  /** @copydoc add_light(const PointLight&) */
  void add_light(const SpotLight& light) { spot_lights_.push_back(&light); }

  /** @brief Removes a light; one that was not added is ignored. */
  void remove_light(const PointLight& light) { std::erase(point_lights_, &light); }
  /** @copydoc remove_light(const PointLight&) */
  void remove_light(const DirectionalLight& light) { std::erase(directional_lights_, &light); }
  /** @copydoc remove_light(const PointLight&) */
  void remove_light(const SpotLight& light) { std::erase(spot_lights_, &light); }

  /** @brief Sets the ambient colour. */
  void set_ambient(const mEn::Vec3& ambient) {
    camera_.ambient = ambient;
    camera_changed_ = true;
  }

  /**
   * @brief Uploads the lights to @p shader.
   *
   * Needed once per frame for each shader that uses lights; depth-only passes can leave it out.
   */
  void prepare(Shader& shader) const;

  /** @brief Draws @p vertex_input without a model transform. */
  void submit(Shader& shader, const VertexInput& vertex_input, RenderMode mode = RenderMode::Triangles);

  /** @brief Draws @p vertex_input placed in the world by @p transform. */
  void submit(Shader& shader, const VertexInput& vertex_input, const Transform& transform,
              RenderMode mode = RenderMode::Triangles);

  /** @brief Draws @p instance_count instances of @p vertex_input. */
  void submit_instanced(Shader& shader, const VertexInput& vertex_input, std::size_t instance_count,
                        RenderMode mode = RenderMode::Triangles);

  /** @brief Draws @p vertex_input as patches of @p patch_vertex_count control points, placed by @p transform. */
  void submit_tessellated(Shader& shader, const VertexInput& vertex_input, std::size_t patch_vertex_count,
                          const Transform& transform);

 private:
  friend class Renderer;

  SceneRenderer() = default;

  // The block in camera.glsl
  struct CameraBlock {
    mEn::Mat4 view;
    mEn::Mat4 projection;
    mEn::Mat4 view_projection;
    alignas(16) mEn::Vec3 position{};
    alignas(16) mEn::Vec3 ambient{};
  };

  struct ShaderInfo {
    std::uint64_t shader;
    UniformLocation model;
    bool has_plain_camera;  // deprecated: the camera in separate uniforms
  };

  /** @brief Makes the instance behind Renderer draw through @p context. */
  void set_context(RenderContext& context);

  /** @brief Binds everything a draw needs; @p transform may be null. */
  RenderContext& bind(Shader& shader, const VertexInput& vertex_input, const Transform* transform);

  void upload_camera();
  [[nodiscard]] const ShaderInfo& info(const Shader& shader);

  RenderContext* context_ = nullptr;  // null only in the instance behind Renderer, until its first begin_scene()
  bool has_camera_        = false;
  bool camera_changed_    = true;  // since the last upload

  CameraBlock camera_;
  std::shared_ptr<MutableBuffer> camera_data_;
  std::shared_ptr<UniformBuffer> camera_buffer_;

  std::vector<ShaderInfo> shaders_;

  std::vector<const PointLight*> point_lights_;
  std::vector<const DirectionalLight*> directional_lights_;
  std::vector<const SpotLight*> spot_lights_;
};

}  // namespace kEn
