#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>
#include <kEn/renderer/texture_format.hpp>

namespace {

class HeadlessDevice : public ::testing::Test {
 protected:
  void SetUp() override {
    device_ = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
    if (device_ != nullptr) {
      device_->files().mount(KEN_TEST_ASSETS);
      return;
    }
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
  }

  [[nodiscard]] kEn::Device& device() const { return *device_; }

 private:
  std::unique_ptr<kEn::Device> device_;
};

TEST_F(HeadlessDevice, TextureRoundTrip) {
  const std::array<std::uint8_t, 16> texels = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

  const auto texture = device().create_texture(kEn::TextureDesc::texture_2d(2, 2, kEn::TextureFormat::RGBA8));
  texture->set_data(std::as_bytes(std::span(texels)));

  std::array<std::uint8_t, 16> result{};
  texture->read_region(std::as_writable_bytes(std::span(result)), {.width = 2, .height = 2});
  EXPECT_EQ(result, texels);
}

TEST_F(HeadlessDevice, ComputeDispatchWritesStorageBuffer) {
  const std::array<std::uint32_t, 4> values = {1, 2, 3, 40};
  const auto buffer                         = device().create_buffer(
      {.size = sizeof(values), .usage = kEn::BufferUsage::Default, .bind_flags = kEn::BufferBind::Storage},
      values.data());
  const auto readback = device().create_mutable_buffer({.size = sizeof(values), .usage = kEn::BufferUsage::Staging});
  const auto storage  = device().create_shader_storage_buffer(buffer);
  const auto shader   = device().create_compute_shader("double_values");

  auto& context = device().context();
  context.set_shader(*shader);
  context.bind_storage_buffer(0, kEn::ShaderStage::Compute, *storage);
  context.dispatch_compute(static_cast<std::uint32_t>(values.size()), 1, 1);
  context.memory_barrier(kEn::MemoryBarrierBit::BufferUpdate);
  context.copy_buffer(*buffer, 0, *readback->underlying_buffer(), 0, sizeof(values));

  std::array<std::uint32_t, 4> result{};
  {
    const auto mapped = readback->map(kEn::MapMode::Read);
    std::memcpy(result.data(), mapped.data().data(), sizeof(result));
  }
  EXPECT_EQ(result, (std::array<std::uint32_t, 4>{2, 4, 6, 80}));
}

// The first device's destruction must not shut GLFW down for the second.
TEST_F(HeadlessDevice, SecondDeviceOutlivesFirst) {
  auto first        = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
  const auto second = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  first.reset();

  const auto texture = second->create_texture(kEn::TextureDesc::texture_2d(1, 1, kEn::TextureFormat::RGBA8));
  EXPECT_NE(texture->native_handle(), 0U);
}

}  // namespace
