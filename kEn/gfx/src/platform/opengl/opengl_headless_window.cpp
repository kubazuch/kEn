#include "opengl_headless_window.hpp"

#include <GLFW/glfw3.h>

namespace kEn {

OpenglHeadlessWindow::OpenglHeadlessWindow(bool enable_debug) {
  if (!glfw_.available()) {
    return;
  }

  glfwDefaultWindowHints();
  glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  // 4.5 for direct state access, which the whole backend relies on
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, enable_debug ? GLFW_TRUE : GLFW_FALSE);
  window_ptr_ = glfwCreateWindow(16, 16, "kEn headless", nullptr, nullptr);
  glfwDefaultWindowHints();  // hints are global: a later Window must not inherit these
}

OpenglHeadlessWindow::~OpenglHeadlessWindow() {
  if (window_ptr_ != nullptr) {
    glfwDestroyWindow(window_ptr_);
  }
}

}  // namespace kEn
