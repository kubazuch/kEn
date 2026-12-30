#pragma once

/** @file
 *  @ingroup ken
 */

#include <kEn/core/core.hpp>

namespace kEn {

/**
 * @brief Keeps the GLFW library initialised for as long as at least one instance is alive.
 *
 * Every owner of a GLFW window holds one: the first instance initialises GLFW, the last one terminates it. Destroy the
 * window before the instance. Main thread only, as GLFW itself.
 */
class GlfwLibrary final {
 public:
  GlfwLibrary();
  ~GlfwLibrary();
  DELETE_COPY_MOVE(GlfwLibrary);

  /** @brief Returns false when GLFW could not be initialised, e.g. without a display. */
  [[nodiscard]] bool available() const noexcept { return available_; }

 private:
  bool available_ = false;
};

}  // namespace kEn
