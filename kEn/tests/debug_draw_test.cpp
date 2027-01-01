#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>

#include <mEn/functions/matrix_projection.hpp>
#include <mEn/functions/matrix_transform.hpp>
#include <mEn/fwd.hpp>

#include <kEn/renderer/debug_draw.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/framebuffer.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/texture_format.hpp>

namespace {

constexpr std::uint32_t kSize = 64;
constexpr mEn::Vec4 kRed{1.F, 0.F, 0.F, 1.F};
constexpr mEn::Vec4 kGreen{0.F, 1.F, 0.F, 1.F};

TEST(Trace, KeepsTheLastPointsInOrder) {
  kEn::Trace trace(3);
  EXPECT_EQ(trace.size(), 0);
  for (int i = 1; i <= 5; ++i) {
    trace.add(mEn::Vec3(static_cast<float>(i)));
  }
  ASSERT_EQ(trace.size(), 3);
  EXPECT_FLOAT_EQ(trace[0].x, 3.F);
  EXPECT_FLOAT_EQ(trace[1].x, 4.F);
  EXPECT_FLOAT_EQ(trace[2].x, 5.F);

  trace.clear();
  trace.add(mEn::Vec3(6.F));
  ASSERT_EQ(trace.size(), 1);
  EXPECT_FLOAT_EQ(trace[0].x, 6.F);
}

/** @brief Draws on a target whose pixels are one unit wide with the camera of @ref look_from(). */
class DebugDrawTest : public ::testing::Test {
 protected:
  void SetUp() override {
    device_ = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
    if (device_ == nullptr) {
      if (KEN_REQUIRE_GL != 0) {
        FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
      }
      GTEST_SKIP() << "no OpenGL 4.5 context";
    }

    kEn::FramebufferSpec spec;
    spec.width       = kSize;
    spec.height      = kSize;
    spec.attachments = {.color_attachments = {kEn::TextureFormat::RGBA32F},
                        .depth_attachment  = kEn::TextureFormat::Depth32F};
    target_          = device_->create_framebuffer(spec);
    device_->context().set_render_target(*target_);
    device_->context().set_viewport(0, 0, kSize, kSize);
    device_->context().set_clear_color({0.F, 0.F, 0.F, 0.F});
    device_->context().clear();

    renderer_ = std::make_unique<kEn::SceneRenderer>(device_->context());
    draw_     = std::make_unique<kEn::DebugDraw>(*device_);
    look_from({0.F, 0.F, 10.F}, {0.F, 1.F, 0.F});
  }

  void look_from(const mEn::Vec3& position, const mEn::Vec3& up) {
    const float half = static_cast<float>(kSize) / 2.F;
    renderer_->begin_scene(position, mEn::lookAt(position, mEn::Vec3(0.F), up),
                           mEn::ortho(-half, half, -half, half, 0.1F, 100.F));
  }

  /** @brief Returns the strongest colour at most @p radius pixels away: smooth lines spread over several. */
  mEn::Vec4 brightest_near(int x, int y, int radius = 1) {
    mEn::Vec4 best(0.F);
    for (int i = x - radius; i <= x + radius; ++i) {
      for (int j = y - radius; j <= y + radius; ++j) {
        const auto color = target_->read_pixel<mEn::Vec4>(0, i, j);
        if (color.r + color.g + color.b > best.r + best.g + best.b) {
          best = color;
        }
      }
    }
    return best;
  }

  void expect_empty(int x, int y) {
    const mEn::Vec4 color = brightest_near(x, y);
    EXPECT_FLOAT_EQ(color.r + color.g + color.b, 0.F) << x << ", " << y;
  }

  std::unique_ptr<kEn::Device> device_;
  std::shared_ptr<kEn::Framebuffer> target_;
  std::unique_ptr<kEn::SceneRenderer> renderer_;
  std::unique_ptr<kEn::DebugDraw> draw_;
};

TEST_F(DebugDrawTest, LinesAreDrawnWhenFlushedAndThenForgotten) {
  draw_->line({-20.F, 10.F, 0.F}, {20.F, 10.F, 0.F}, kRed);
  draw_->line({-20.F, -10.F, 0.F}, {20.F, -10.F, 0.F}, kGreen);
  expect_empty(32, 42);

  draw_->flush(*renderer_);
  EXPECT_GT(brightest_near(32, 42).r, 0.4F);
  EXPECT_FLOAT_EQ(brightest_near(32, 42).g, 0.F);
  EXPECT_GT(brightest_near(32, 22).g, 0.4F);
  expect_empty(32, 32);

  device_->context().clear();
  draw_->flush(*renderer_);
  expect_empty(32, 42);

  // The next batch has another size
  draw_->line({-20.F, 0.F, 0.F}, {20.F, 0.F, 0.F}, kRed);
  draw_->flush(*renderer_);
  EXPECT_GT(brightest_near(32, 32).r, 0.4F);
  expect_empty(32, 22);
}

TEST_F(DebugDrawTest, PolylinesAndTracesConnectTheirPoints) {
  constexpr std::array<mEn::Vec3, 3> kPoints = {{{-20.F, -20.F, 0.F}, {20.F, -20.F, 0.F}, {20.F, 20.F, 0.F}}};
  draw_->polyline(kPoints, kRed);
  draw_->flush(*renderer_);
  EXPECT_GT(brightest_near(32, 12).r, 0.4F);
  EXPECT_GT(brightest_near(52, 32).r, 0.4F);
  expect_empty(32, 32);

  draw_->polyline(kPoints, kRed, true);
  draw_->flush(*renderer_);
  EXPECT_GT(brightest_near(32, 32).r, 0.3F);

  device_->context().clear();
  kEn::Trace trace(2);
  for (const mEn::Vec3& point : kPoints) {
    trace.add(point);
  }
  draw_->trace(trace, kGreen);
  draw_->flush(*renderer_);
  expect_empty(32, 12);  // the first point was dropped
  EXPECT_GT(brightest_near(52, 32).g, 0.4F);
}

TEST_F(DebugDrawTest, AxesFollowTheFrame) {
  draw_->axes(mEn::translate(mEn::Mat4(1.F), mEn::Vec3(-10.F, -10.F, 0.F)), 20.F);
  draw_->flush(*renderer_);
  EXPECT_GT(brightest_near(32, 22).r, 0.4F);
  EXPECT_GT(brightest_near(22, 32).g, 0.4F);
  expect_empty(12, 22);
}

// Back faces are culled by default, so this also checks that the grid always faces the camera
TEST_F(DebugDrawTest, GridLiesOnThePlaneTheCameraSees) {
  const kEn::GridStyle style{.cell_size    = 20.F,
                             .major_color  = {1.F, 1.F, 1.F, 1.F},
                             .minor_color  = {1.F, 1.F, 1.F, 1.F},
                             .x_axis_color = {1.F, 0.F, 0.F, 1.F},
                             .y_axis_color = {0.F, 1.F, 0.F, 1.F},
                             .z_axis_color = {0.F, 0.F, 1.F, 1.F}};
  struct View {
    mEn::Vec3 position;
    mEn::Vec3 up;
    int across;  // the axis seen as the horizontal line
    int upright;
  };
  constexpr std::array<View, 6> kViews = {
      {{.position = {0.F, 0.F, 10.F}, .up = {0.F, 1.F, 0.F}, .across = 0, .upright = 1},
       {.position = {0.F, 0.F, -10.F}, .up = {0.F, 1.F, 0.F}, .across = 0, .upright = 1},
       {.position = {10.F, 0.F, 0.F}, .up = {0.F, 1.F, 0.F}, .across = 2, .upright = 1},
       {.position = {-10.F, 0.F, 0.F}, .up = {0.F, 1.F, 0.F}, .across = 2, .upright = 1},
       {.position = {0.F, 10.F, 0.F}, .up = {0.F, 0.F, -1.F}, .across = 0, .upright = 2},
       {.position = {0.F, -10.F, 0.F}, .up = {0.F, 0.F, -1.F}, .across = 0, .upright = 2}}};
  for (const View& view : kViews) {
    SCOPED_TRACE(::testing::Message() << view.position.x << ' ' << view.position.y << ' ' << view.position.z);
    device_->context().clear();
    look_from(view.position, view.up);
    draw_->grid(style);
    draw_->flush(*renderer_);

    const mEn::Vec4 across  = brightest_near(42, 32, 3);
    const mEn::Vec4 upright = brightest_near(32, 42, 3);
    for (int axis = 0; axis < 3; ++axis) {
      EXPECT_EQ(across[axis] > 0.2F, axis == view.across) << axis;
      EXPECT_EQ(upright[axis] > 0.2F, axis == view.upright) << axis;
    }
  }
}

}  // namespace
