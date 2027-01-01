#include "shader_library.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <kEn/renderer/device.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/util/utf8_path.hpp>

namespace kEn {

namespace {

std::string make_key(const std::filesystem::path& path, std::string_view variant) {
  return util::path_to_utf8(path.lexically_normal()) + "|" + std::string(variant);
}

}  // namespace

std::shared_ptr<Shader> ShaderLibrary::load(const std::filesystem::path& path, ShaderConfig config) {
  std::string variant = "graphics";
  for (const ShaderStage stage : {ShaderStage::Geometry, ShaderStage::TessControl, ShaderStage::TessEvaluation}) {
    variant += config.stages.test(stage) ? '1' : '0';
  }

  std::string key = make_key(path, variant);
  if (const auto it = shaders_.find(key); it != shaders_.end()) {
    return it->second;
  }
  auto shader = device_->create_shader(path, config);
  return shaders_.emplace(std::move(key), std::move(shader)).first->second;
}

std::shared_ptr<Shader> ShaderLibrary::load_compute(const std::filesystem::path& path) {
  std::string key = make_key(path, "compute");
  if (const auto it = shaders_.find(key); it != shaders_.end()) {
    return it->second;
  }
  auto shader = device_->create_compute_shader(path);
  return shaders_.emplace(std::move(key), std::move(shader)).first->second;
}

}  // namespace kEn
