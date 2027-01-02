#include "mesh.hpp"

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <kEn/core/application.hpp>
#include <kEn/core/assert.hpp>
#include <kEn/core/transform.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/material.hpp>
#include <kEn/renderer/renderer.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>

namespace kEn {

Mesh::Mesh(std::string_view mesh_name, const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices,
           std::shared_ptr<kEn::Material> mesh_material)
    : Mesh(kEn::device(), mesh_name, vertices, indices, std::move(mesh_material)) {}

Mesh::Mesh(Device& device, std::string_view mesh_name, const std::vector<Vertex>& vertices,
           const std::vector<uint32_t>& indices, std::shared_ptr<kEn::Material> mesh_material)
    : name(mesh_name), material(std::move(mesh_material)), vao_(device.create_vertex_input()) {
  KEN_CORE_ASSERT(material != nullptr, "A mesh needs a material");
  const std::shared_ptr<Buffer> vbo = device.create_buffer(
      {.size = vertices.size() * sizeof(Vertex), .usage = BufferUsage::Immutable, .bind_flags = BufferBind::Vertex},
      vertices.data());
  vao_->add_vertex_stream({.buffer = vbo, .layout = kVertexLayout});

  const std::shared_ptr<Buffer> ebo = device.create_buffer(
      {.size = indices.size() * sizeof(uint32_t), .usage = BufferUsage::Immutable, .bind_flags = BufferBind::Index},
      indices.data());
  vao_->set_index_buffer(ebo);
}

void Mesh::submit(SceneRenderer& renderer, Shader& shader, const Transform& transform) const {
  material->apply(shader, renderer.context());
  renderer.submit(shader, *vao_, transform);
}

void Mesh::render(Shader& shader, const Transform& transform) const {
  submit(Renderer::default_instance(), shader, transform);
}

}  // namespace kEn
