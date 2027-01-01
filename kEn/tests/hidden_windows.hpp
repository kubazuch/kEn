#pragma once

#include <GLFW/glfw3.h>

#include <kEn/core/core.hpp>
#include <kEn/core/glfw_library.hpp>

/**
 * @brief Keeps the windows created during its lifetime invisible.
 *
 * Every test that creates an Application needs one: a visible window takes the focus from whoever uses the computer,
 * and their input would reach the test. Create it after any headless device, which resets the window hints.
 */
class HiddenWindows {
 public:
  HiddenWindows() {
    if (glfw_.available()) {
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }
  }
  ~HiddenWindows() {
    if (glfw_.available()) {
      glfwDefaultWindowHints();
    }
  }
  DELETE_COPY_MOVE(HiddenWindows);

 private:
  kEn::GlfwLibrary glfw_;  // keeps the window hints
};
