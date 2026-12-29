#include "glfw_library.hpp"

#include <GLFW/glfw3.h>

#include <cstddef>

#include <kEn/core/log.hpp>

namespace kEn {

namespace {

// instances that hold GLFW initialised
std::size_t& user_count() {
  static std::size_t count = 0;
  return count;
}

void error_callback(int error_code, const char* description) {
  KEN_CORE_ERROR("GLFW Error #{0}: {1}", error_code, description);
}

}  // namespace

GlfwLibrary::GlfwLibrary() {
  if (user_count() == 0) {
    glfwSetErrorCallback(error_callback);
    if (glfwInit() == GLFW_FALSE) {
      return;
    }
  }

  ++user_count();
  available_ = true;
}

GlfwLibrary::~GlfwLibrary() {
  if (!available_) {
    return;
  }

  --user_count();
  if (user_count() == 0) {
    glfwTerminate();
  }
}

}  // namespace kEn
