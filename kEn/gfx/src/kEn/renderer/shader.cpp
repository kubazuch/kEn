#include "shader.hpp"

#include <atomic>
#include <cstdint>

namespace kEn {

namespace {

std::uint64_t next_id() {
  static std::atomic<std::uint64_t> last = 0;
  return ++last;
}

}  // namespace

Shader::Shader() : id_(next_id()) {}

}  // namespace kEn
