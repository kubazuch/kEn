#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

#include <kEn/core/core.hpp>
#include <kEn/renderer/shader.hpp>

/** @file
 *  @ingroup ken
 */

namespace kEn {

class Device;

/**
 * @brief Compiles every shader once and shares it between its users.
 *
 * Reach the one of a device through Device::shaders().
 *
 * @warning A shared program also shares the values of its uniforms: a user has to set all that it relies on before
 *          drawing. Use Device::create_shader() for a program of your own.
 */
class ShaderLibrary {
 public:
  /** @brief Creates an empty library whose shaders are created by @p device. */
  explicit ShaderLibrary(Device& device) : device_(&device) {}

  /**
   * @brief Returns the program made of the files at @p path, see Device::create_shader().
   *
   * The same path with other stages is another program. A shader that fails to load is not remembered.
   */
  [[nodiscard]] std::shared_ptr<Shader> load(const std::filesystem::path& path, ShaderConfig config = {});

  /** @brief Returns the compute program at @p path, see Device::create_compute_shader(). */
  [[nodiscard]] std::shared_ptr<Shader> load_compute(const std::filesystem::path& path);

  /** @brief Forgets all shaders, so that the next load reads the files again. Shaders in use stay valid. */
  void clear() { shaders_.clear(); }

  DELETE_COPY_MOVE(ShaderLibrary);
  ~ShaderLibrary() = default;

 private:
  Device* device_;
  std::unordered_map<std::string, std::shared_ptr<Shader>> shaders_;
};

}  // namespace kEn
