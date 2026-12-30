#pragma once

#include <memory>

#include <kEn/core/core.hpp>

/** @file
 *  @ingroup ken
 */

struct GLFWwindow;

namespace kEn {

class Device;

/**
 * @brief Abstract interface for the Dear ImGui renderer backend.
 *
 * Owns the renderer-specific ImGui backend lifecycle (init, shutdown, per-frame
 * new_frame / render). GLFW platform backend calls (ImGui_ImplGlfw_*) are the
 * responsibility of each concrete implementation since they are tied to the
 * renderer init path (e.g. `ImGui_ImplOpenGL3_Init()`).
 *
 * Owned by ImguiLayer from attach to detach.
 */
class ImguiBackend {
 public:
  /** @brief Creates the backend that draws with the graphics API of @p device. */
  [[nodiscard]] static std::unique_ptr<ImguiBackend> create(const Device& device);

  virtual ~ImguiBackend() = default;

  /** @brief Initializes the platform and renderer ImGui backends. */
  virtual void init(GLFWwindow* window) = 0;
  /** @brief Shuts down the platform and renderer ImGui backends. */
  virtual void shutdown() = 0;
  /** @brief Calls the backend New Frame functions before ImGui::NewFrame(). */
  virtual void new_frame() = 0;
  /** @brief Submits accumulated draw data and handles multi-viewport rendering. */
  virtual void render() = 0;
};

}  // namespace kEn
