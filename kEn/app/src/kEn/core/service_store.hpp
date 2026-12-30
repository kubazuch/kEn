#pragma once

/** @file
 *  @brief Objects that live as long as their owner, one per type.
 *  @ingroup ken
 */

#include <algorithm>
#include <memory>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#include <kEn/core/core.hpp>

namespace kEn {

/**
 * @brief Owns at most one object of each type, created on first use.
 *
 * Lets modules keep state for as long as the Application lives without the Application knowing their types. Objects are
 * destroyed in the reverse order of their creation, so a service may use those its constructor asked for. Not thread
 * safe.
 */
class ServiceStore final {
 public:
  ServiceStore() = default;
  ~ServiceStore() {
    while (!services_.empty()) {
      const Service last = std::move(services_.back());  // keeps the store valid while the service is destroyed
      services_.pop_back();
    }
  }
  DELETE_COPY_MOVE(ServiceStore);

  /**
   * @brief Returns the service of type @p T, creating it first if there is none.
   * @param args  Constructor arguments; ignored when the service exists.
   */
  template <typename T, typename... Args>
  T& get_or_create(Args&&... args) {
    const std::type_index type = typeid(T);
    if (const auto it = std::ranges::find(services_, type, &Service::type); it != services_.end()) {
      return *static_cast<T*>(it->object.get());
    }

    auto object = std::make_unique<T>(std::forward<Args>(args)...);
    T& result   = *object;
    services_.push_back(
        {type, {object.release(), [](void* service) { std::default_delete<T>{}(static_cast<T*>(service)); }}});
    return result;
  }

 private:
  struct Service {
    std::type_index type;
    std::unique_ptr<void, void (*)(void*)> object;
  };

  std::vector<Service> services_;
};

}  // namespace kEn
