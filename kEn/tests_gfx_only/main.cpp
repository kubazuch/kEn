#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

#include <kEn/renderer/device.hpp>
#include <kEn/renderer/texture.hpp>
#include <kEn/renderer/texture_format.hpp>

// Linking kEn::gfx must not bring in the headers of the modules above it
#if __has_include(<kEn/core/application.hpp>) || __has_include(<kEn/scene/game_object.hpp>) || \
    __has_include(<kEn/scene/assets/model.hpp>) || __has_include(<kEn/util/file_dialog.hpp>)
#error "kEn::gfx exposes headers of modules it does not link"
#endif

int main() {
  const auto device = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
  if (device == nullptr) {
    std::puts("no OpenGL 4.5 context");
    return KEN_REQUIRE_GL != 0 ? 1 : 77;
  }

  const std::array<std::uint8_t, 4> texel = {1, 2, 3, 4};
  const auto texture = device->create_texture(kEn::TextureDesc::texture_2d(1, 1, kEn::TextureFormat::RGBA8));
  texture->set_data(std::as_bytes(std::span(texel)));

  std::array<std::uint8_t, 4> result{};
  texture->read_region(std::as_writable_bytes(std::span(result)), {.width = 1, .height = 1});
  return std::ranges::equal(texel, result) ? 0 : 1;
}
