#pragma once

/**
 * @file mesh.hpp
 * @brief GPU mesh primitive and its vertex layout.
 * @ingroup ken
 */

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <mEn/vec2.hpp>
#include <mEn/vec3.hpp>
#include <mEn/vec4.hpp>

#include <kEn/core/core.hpp>
#include <kEn/core/transform.hpp>
#include <kEn/renderer/material.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>

namespace kEn {

class Device;
class SceneRenderer;

/**
 * @brief Per-vertex data uploaded to the GPU.
 *
 * The tangent is stored as a @c Vec4: @c xyz holds the tangent direction and
 * @c w holds the bitangent handedness sign (+1 or -1).  The bitangent is
 * reconstructed in the vertex shader as @c cross(N, T) * sign.
 */
struct Vertex {
  mEn::Vec3 pos;            ///< Object-space position.
  mEn::Vec3 normal;         ///< Object-space normal (unit length).
  mEn::Vec4 tangent;        ///< xyz = tangent (unit), w = bitangent sign.
  mEn::Vec2 texture_coord;  ///< UV coordinates.
};

/**
 * @brief A single draw call unit: a VAO plus a @ref Material.
 *
 * Vertex and index data are uploaded to immutable GPU buffers at construction
 * and the CPU copies are discarded immediately.  The mesh is therefore
 * move-only; copying is deleted because the VAO cannot be duplicated cheaply.
 * The material is shared: meshes of a model that have the same one in the file use one object.
 *
 * @ref submit applies the material uniforms and issues a single indexed draw
 * call through a @ref SceneRenderer.
 */
class Mesh {
 public:
  std::string name;                         ///< Debug name from the source asset.
  std::shared_ptr<kEn::Material> material;  ///< Surface description applied before each draw; may be shared.

  /**
   * @brief Upload vertex and index data to immutable GPU buffers.
   *
   * @param device         Device that creates the buffers; must outlive the mesh.
   * @param mesh_name      Debug name (stored as-is).
   * @param vertices       Vertex data; copied into a GPU buffer and then discarded.
   * @param indices        Index data; copied into a GPU buffer and then discarded.
   * @param mesh_material  Surface material; must not be null.
   */
  Mesh(Device& device, std::string_view mesh_name, const std::vector<Vertex>& vertices,
       const std::vector<uint32_t>& indices, std::shared_ptr<kEn::Material> mesh_material);

  /** @brief Creates the mesh on the device of the current Application. */
  Mesh(std::string_view mesh_name, const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices,
       std::shared_ptr<kEn::Material> mesh_material);

  Mesh(const Mesh&)            = delete;
  Mesh& operator=(const Mesh&) = delete;
  Mesh(Mesh&&)                 = default;
  Mesh& operator=(Mesh&&)      = default;

  /**
   * @brief Apply the material and issue an indexed draw call.
   *
   * @param renderer   Renderer whose frame the mesh is drawn in.
   * @param shader     The active shader program.
   * @param transform  World transform uploaded as model matrix uniforms.
   */
  void submit(SceneRenderer& renderer, Shader& shader, const Transform& transform) const;

  /** @brief Draws the mesh with Renderer::default_instance(). */
  KEN_DEPRECATED("use submit() with a SceneRenderer")
  void render(Shader& shader, const Transform& transform) const;

  /**
   * @brief Compile-time vertex attribute layout for VAO setup.
   *
   * Attributes: @c a_Position (Float3), @c a_Normal (Float3),
   * @c a_Tangent (Float4), @c a_TexCoord (Float2).
   */
  static constexpr auto kVertexLayout = make_vertex_layout<Vertex>({
      {shader_data_type::Float3, "a_Position", offsetof(Vertex, pos)},
      {shader_data_type::Float3, "a_Normal", offsetof(Vertex, normal)},
      {shader_data_type::Float4, "a_Tangent", offsetof(Vertex, tangent)},
      {shader_data_type::Float2, "a_TexCoord", offsetof(Vertex, texture_coord)},
  });

 private:
  std::unique_ptr<VertexInput> vao_;
};

}  // namespace kEn
