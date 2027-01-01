#include "debug_draw.hpp"

#include <array>
#include <cstddef>
#include <span>

#include <mEn/fwd.hpp>

#include <kEn/core/assert.hpp>
#include <kEn/core/profile.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/shader_data_type.hpp>
#include <kEn/renderer/vertex_input.hpp>

namespace kEn {

Trace::Trace(std::size_t capacity) : capacity_(capacity) {
  KEN_CORE_ASSERT(capacity > 0, "A trace needs room for at least one point");
}

void Trace::add(const mEn::Vec3& point) {
  if (points_.size() < capacity_) {
    points_.push_back(point);
    return;
  }
  points_[oldest_] = point;
  oldest_          = (oldest_ + 1) % capacity_;
}

void Trace::clear() {
  points_.clear();
  oldest_ = 0;
}

DebugDraw::DebugDraw(Device& device)
    : line_shader_(device.create_shader("debug_line")),
      line_buffer_(device.create_mutable_buffer(
          {.size = sizeof(Vertex), .usage = BufferUsage::Dynamic, .bind_flags = BufferBind::Vertex})),
      line_input_(device.create_vertex_input()),
      grid_shader_(device.create_shader("debug_grid")),
      grid_input_(device.create_vertex_input()) {
  static constexpr auto kLineLayout =
      make_vertex_layout<Vertex>({{ShaderDataType::Float3, "a_Position", offsetof(Vertex, position)},
                                  {ShaderDataType::Float4, "a_Color", offsetof(Vertex, color)}});
  line_input_->add_vertex_stream({.buffer = line_buffer_->underlying_buffer(), .layout = kLineLayout});

  static constexpr std::array<mEn::Vec2, 4> kCorners = {{{-1.F, -1.F}, {1.F, -1.F}, {-1.F, 1.F}, {1.F, 1.F}}};
  static constexpr auto kCornerLayout = make_vertex_layout<mEn::Vec2>({{ShaderDataType::Float2, "a_Corner", 0}});
  grid_input_->add_vertex_stream(
      {.buffer = device.create_buffer(
           {.size = sizeof(kCorners), .usage = BufferUsage::Immutable, .bind_flags = BufferBind::Vertex},
           kCorners.data()),
       .layout = kCornerLayout});
}

void DebugDraw::line(const mEn::Vec3& from, const mEn::Vec3& to, const mEn::Vec4& color) {
  vertices_.push_back({.position = from, .color = color});
  vertices_.push_back({.position = to, .color = color});
}

void DebugDraw::polyline(std::span<const mEn::Vec3> points, const mEn::Vec4& color, bool closed) {
  for (std::size_t i = 1; i < points.size(); ++i) {
    line(points[i - 1], points[i], color);
  }
  if (closed && points.size() > 2) {
    line(points.back(), points.front(), color);
  }
}

void DebugDraw::trace(const Trace& trace, const mEn::Vec4& color) {
  for (std::size_t i = 1; i < trace.size(); ++i) {
    line(trace[i - 1], trace[i], color);
  }
}

void DebugDraw::axes(const mEn::Mat4& local_to_world, float length) {
  const mEn::Vec3 origin(local_to_world[3]);
  line(origin, origin + mEn::Vec3(local_to_world[0]) * length, {1.F, 0.F, 0.F, 1.F});
  line(origin, origin + mEn::Vec3(local_to_world[1]) * length, {0.F, 1.F, 0.F, 1.F});
  line(origin, origin + mEn::Vec3(local_to_world[2]) * length, {0.F, 0.F, 1.F, 1.F});
}

void DebugDraw::flush(SceneRenderer& renderer) {
  KEN_PROFILE_FUNCTION();
  if (!vertices_.empty()) {
    // The buffer has exactly the size of the data, because the vertex input draws all of it
    line_buffer_->set_data(vertices_.data(), vertices_.size() * sizeof(Vertex));
    renderer.submit(*line_shader_, *line_input_, RenderMode::Lines);
    vertices_.clear();
  }
  if (grid_) {
    draw_grid(renderer, *grid_);
    grid_.reset();
  }
}

void DebugDraw::draw_grid(SceneRenderer& renderer, const GridStyle& style) {
  grid_shader_->set_uniform("u_Radius", style.radius);
  grid_shader_->set_uniform("u_CellSize", style.cell_size);
  grid_shader_->set_uniform("u_MinCellPixels", style.min_cell_pixels);
  grid_shader_->set_uniform("u_MajorColor", style.major_color);
  grid_shader_->set_uniform("u_MinorColor", style.minor_color);
  grid_shader_->set_uniform("u_AxisColors[0]", style.x_axis_color);
  grid_shader_->set_uniform("u_AxisColors[1]", style.y_axis_color);
  grid_shader_->set_uniform("u_AxisColors[2]", style.z_axis_color);
  renderer.submit(*grid_shader_, *grid_input_, RenderMode::TriangleStrip);
}

}  // namespace kEn
