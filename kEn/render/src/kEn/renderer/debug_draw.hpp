#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <mEn/mat4.hpp>
#include <mEn/vec3.hpp>
#include <mEn/vec4.hpp>

#include <kEn/core/core.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/vertex_input.hpp>

/** @file
 *  @ingroup ken
 *  @brief Lines, axes, traces and a ground grid for tools and debugging.
 */

namespace kEn {

class Device;
class SceneRenderer;

/** @brief Remembers the last points of a path, e.g. of a moving object. Draw it with DebugDraw::trace(). */
class Trace final {
 public:
  /** @brief Creates an empty trace that holds at most @p capacity points; must be positive. */
  explicit Trace(std::size_t capacity);

  /** @brief Adds a point at the end; the oldest one is dropped if the trace is full. */
  void add(const mEn::Vec3& point);

  /** @brief Removes all points. */
  void clear();

  /** @brief Returns the number of points. */
  [[nodiscard]] std::size_t size() const { return points_.size(); }

  /** @brief Returns the point at @p index, counted from the oldest one. */
  [[nodiscard]] const mEn::Vec3& operator[](std::size_t index) const {
    return points_[(oldest_ + index) % points_.size()];
  }

 private:
  std::size_t capacity_;
  std::size_t oldest_ = 0;  // stays 0 until the trace is full
  std::vector<mEn::Vec3> points_;
};

/** @brief Looks of the grid drawn by DebugDraw::grid(). Lengths are in world units. */
struct GridStyle {
  float cell_size       = 0.1F;   /**< Smallest distance between lines; grows tenfold as the camera moves away. */
  float min_cell_pixels = 2.0F;   /**< Cells grow when they would become smaller than this on the screen. */
  float radius          = 100.0F; /**< Distance from the camera at which the grid has faded out. An orthographic camera
                                       that sees more than this enlarges it. */
  mEn::Vec4 major_color  = {0.7F, 0.7F, 0.7F, 1.0F};          /**< Every tenth line. */
  mEn::Vec4 minor_color  = {0.3F, 0.3F, 0.3F, 1.0F};          /**< Lines in between. */
  mEn::Vec4 x_axis_color = {0.6196F, 0.2353F, 0.2902F, 1.0F}; /**< Line along the X axis. */
  mEn::Vec4 y_axis_color = {0.2353F, 0.5137F, 0.2275F, 1.0F}; /**< Line along the Y axis. */
  mEn::Vec4 z_axis_color = {0.2275F, 0.3529F, 0.5137F, 1.0F}; /**< Line along the Z axis. */
};

/**
 * @brief Collects lines during a frame and draws them together.
 *
 * @code{.cpp}
 * debug_draw.axes(object.transform().local_to_world_matrix());
 * debug_draw.line(from, to, {1.F, 1.F, 0.F, 1.F});
 * debug_draw.grid();
 * debug_draw.flush(renderer);  // after the opaque objects of the scene
 * @endcode
 *
 * Nothing is remembered after @ref flush(), so add everything again for each frame, in Layer::on_render().
 *
 * It draws with the depth, blend and rasterizer states that are set. To show lines through other objects, flush them
 * separately with a depth state that has the depth test disabled.
 */
class DebugDraw final {
 public:
  /** @brief Creates an empty batch. @p device must outlive it. */
  explicit DebugDraw(Device& device);
  ~DebugDraw() = default;
  DELETE_COPY_MOVE(DebugDraw);

  /** @brief Adds a line. */
  void line(const mEn::Vec3& from, const mEn::Vec3& to, const mEn::Vec4& color);

  /** @brief Adds lines between consecutive points, and from the last to the first one if @p closed. */
  void polyline(std::span<const mEn::Vec3> points, const mEn::Vec4& color, bool closed = false);

  /** @brief Adds the path of a trace. */
  void trace(const Trace& trace, const mEn::Vec4& color);

  /** @brief Adds the axes of the frame @p local_to_world, @p length long in its units: X red, Y green, Z blue. */
  void axes(const mEn::Mat4& local_to_world, float length = 1.0F);

  /**
   * @brief Shows an endless grid on the XZ plane, drawn after all lines.
   *
   * An orthographic camera that looks exactly along the Z or X axis gets it on the XY or YZ plane instead. There is one
   * grid per flush; a second call changes its style.
   */
  void grid(const GridStyle& style = {}) { grid_ = style; }

  /** @brief Draws everything added since the last flush, all lines in one draw call, and forgets it. */
  void flush(SceneRenderer& renderer);

 private:
  struct Vertex {
    mEn::Vec3 position;
    mEn::Vec4 color;
  };

  void draw_grid(SceneRenderer& renderer, const GridStyle& style);

  std::vector<Vertex> vertices_;  // two per line
  std::optional<GridStyle> grid_;

  std::shared_ptr<Shader> line_shader_;
  std::shared_ptr<MutableBuffer> line_buffer_;
  std::unique_ptr<VertexInput> line_input_;
  std::shared_ptr<Shader> grid_shader_;
  std::unique_ptr<VertexInput> grid_input_;
};

}  // namespace kEn
