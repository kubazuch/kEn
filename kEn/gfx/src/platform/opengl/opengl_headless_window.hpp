#pragma once

#include <kEn/core/core.hpp>
#include <kEn/core/glfw_library.hpp>

struct GLFWwindow;

namespace kEn {

/** @brief Hidden window whose only purpose is to own an OpenGL 4.5 core context. */
class OpenglHeadlessWindow final {
 public:
  explicit OpenglHeadlessWindow(bool enable_debug);
  ~OpenglHeadlessWindow();
  DELETE_COPY_MOVE(OpenglHeadlessWindow);

  /** @brief The window, or nullptr when no context could be created. */
  [[nodiscard]] GLFWwindow* native_window() const noexcept { return window_ptr_; }

 private:
  GlfwLibrary glfw_;  // first: must outlive the window
  GLFWwindow* window_ptr_ = nullptr;
};

}  // namespace kEn
