#pragma once

/** @file
 *  @ingroup ken
 */

#include <kEn/core/assert.hpp>
#include <kEn/core/core.hpp>

namespace kEn {

/**
 * @brief Makes an object globally reachable for exactly as long as this guard lives.
 *
 * The guard does not own the object. The owner of the object holds the guard next to it, so global access ends together
 * with the object and a new instance may follow. Only one guard per type may exist at a time.
 *
 * @tparam T  Type of the published object.
 */
template <typename T>
class ScopedInstance final {
 public:
  /** @brief Publishes @p object, which must outlive the guard. */
  explicit ScopedInstance(T& object) {
    KEN_CORE_ASSERT(current_ == nullptr, "Only one instance may exist at a time");
    current_ = &object;
  }
  ~ScopedInstance() { current_ = nullptr; }
  DELETE_COPY_MOVE(ScopedInstance);

  /** @brief Returns true while an object is published. */
  [[nodiscard]] static bool exists() noexcept { return current_ != nullptr; }

  /** @brief Returns the published object. Asserts that there is one. */
  [[nodiscard]] static T& get() {
    KEN_CORE_ASSERT(current_ != nullptr, "No instance exists");
    return *current_;
  }

 private:
  static inline T* current_ = nullptr;
};

}  // namespace kEn
