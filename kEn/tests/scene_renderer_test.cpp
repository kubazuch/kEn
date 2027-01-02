#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <string_view>

#include <mEn/functions/matrix_transform.hpp>
#include <mEn/fwd.hpp>

#include <kEn/core/scoped_instance.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/framebuffer.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/renderer.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/shader_data_type.hpp>
#include <kEn/renderer/texture_format.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/scene/assets/model.hpp>
#include <kEn/scene/components/light.hpp>
#include <kEn/scene/components/model_component.hpp>
#include <kEn/scene/game_object.hpp>

namespace {

constexpr std::string_view kVertexSource = R"(#version 450 core
layout(location = 0) in vec3 a_Position;
uniform mat4 u_VP;
void main() { gl_Position = u_VP * vec4(a_Position, 1.0); }
)";

// Shows what the renderer uploaded: ambient red, camera x and the number of point lights
constexpr std::string_view kFragmentSource = R"(#version 450 core
layout(location = 0) out vec4 o_Color;
uniform vec3 u_Ambient;
uniform vec3 u_CameraPos;
uniform int u_PointCount;
void main() { o_Color = vec4(u_Ambient.r, u_CameraPos.x, float(u_PointCount), 1.0); }
)";

struct TestVertex {
  mEn::Vec3 pos;
};

class SceneRendererTest : public ::testing::Test {
 protected:
  void SetUp() override {
    device_ = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
    if (device_ == nullptr) {
      if (KEN_REQUIRE_GL != 0) {
        FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
      }
      GTEST_SKIP() << "no OpenGL 4.5 context";
    }

    device_->files().mount(KEN_TEST_ASSETS);
    shader_ = device_->create_shader("scene_probe", kVertexSource, kFragmentSource);

    static constexpr std::array<TestVertex, 3> kTriangle = {
        {{{-1.F, -1.F, 0.F}}, {{3.F, -1.F, 0.F}}, {{-1.F, 3.F, 0.F}}}};
    static constexpr auto kLayout =
        kEn::make_vertex_layout<TestVertex>({{kEn::ShaderDataType::Float3, "a_Position", 0}});
    triangle_ = device_->create_vertex_input();
    triangle_->add_vertex_stream(
        {.buffer = device_->create_buffer(
             {.size = sizeof(kTriangle), .usage = kEn::BufferUsage::Immutable, .bind_flags = kEn::BufferBind::Vertex},
             kTriangle.data()),
         .layout = kLayout});

    kEn::FramebufferSpec spec;
    spec.width       = 1;
    spec.height      = 1;
    spec.attachments = {.color_attachments = {kEn::TextureFormat::RGBA32F}};
    target_          = device_->create_framebuffer(spec);
    device_->context().set_render_target(*target_);
    device_->context().set_viewport(0, 0, 1, 1);
    // Alpha carries a value as well
    device_->context().set_blend_state(*device_->create_blend_state({.blend_enabled = false}));
  }

  /** @brief Draws a triangle over the whole target and returns what the shader was given. */
  mEn::Vec4 draw(kEn::SceneRenderer& renderer) {
    renderer.prepare(*shader_);
    renderer.submit(*shader_, *triangle_);
    return target_->read_pixel<mEn::Vec4>(0, 0, 0);
  }

  std::unique_ptr<kEn::Device> device_;
  std::shared_ptr<kEn::Shader> shader_;
  std::unique_ptr<kEn::VertexInput> triangle_;
  std::shared_ptr<kEn::Framebuffer> target_;
};

void expect_probe(const mEn::Vec4& probe, float ambient, float camera_x, float point_lights) {
  EXPECT_FLOAT_EQ(probe.x, ambient);
  EXPECT_FLOAT_EQ(probe.y, camera_x);
  EXPECT_FLOAT_EQ(probe.z, point_lights);
}

TEST_F(SceneRendererTest, InstancesKeepTheirOwnCameraAndLights) {
  kEn::GameObject light_object;
  const auto& light = light_object.emplace_component<kEn::PointLight>();

  kEn::SceneRenderer first(device_->context());
  kEn::SceneRenderer second(device_->context());
  first.set_ambient({0.25F, 0.F, 0.F});
  first.add_light(light);
  second.set_ambient({0.5F, 0.F, 0.F});

  // Interleaved: starting the second scene must not disturb the first
  const mEn::Mat4 identity(1.F);
  first.begin_scene({1.F, 0.F, 0.F}, identity, identity);
  second.begin_scene({2.F, 0.F, 0.F}, identity, identity);
  expect_probe(draw(first), 0.25F, 1.F, 1.F);
  expect_probe(draw(second), 0.5F, 2.F, 0.F);

  first.end_scene();
  first.remove_light(light);
  first.begin_scene({3.F, 0.F, 0.F}, identity, identity);
  expect_probe(draw(first), 0.25F, 3.F, 0.F);
}

TEST_F(SceneRendererTest, CameraBlockHoldsTheCameraOfEachInstance) {
  const auto probe = device_->create_shader("camera_probe");
  const auto shows = [&](kEn::SceneRenderer& renderer) {
    renderer.submit(*probe, *triangle_);
    return target_->read_pixel<mEn::Vec4>(0, 0, 0);
  };
  const auto moved = [](float x) { return mEn::translate(mEn::Mat4(1.F), {x, 0.F, 0.F}); };

  kEn::SceneRenderer first(device_->context());
  kEn::SceneRenderer second(device_->context());
  first.set_ambient({0.25F, 0.F, 0.F});
  first.begin_scene({1.F, 0.F, 0.F}, moved(2.F), moved(3.F));
  second.begin_scene({4.F, 0.F, 0.F}, moved(5.F), moved(6.F));

  const auto expect_first = [&](float ambient) {
    const mEn::Vec4 color = shows(first);
    expect_probe(color, ambient, 1.F, 32.F);
    EXPECT_FLOAT_EQ(color.w, 5.F);
  };
  expect_first(0.25F);
  expect_probe(shows(second), 0.F, 4.F, 65.F);
  first.set_ambient({0.5F, 0.F, 0.F});  // in the middle of a scene
  expect_first(0.5F);
}

TEST_F(SceneRendererTest, ModelsNeedNoApplication) {
  kEn::GameObject object;
  object.emplace_component<kEn::ModelComponent>(std::make_shared<kEn::Model>(*device_, "triangle.obj"));

  kEn::SceneRenderer renderer(device_->context());
  const mEn::Mat4 identity(1.F);
  renderer.begin_scene({4.F, 0.F, 0.F}, identity, identity);
  object.submit(renderer, *shader_, 0.0);
  EXPECT_FALSE(kEn::ScopedInstance<kEn::Renderer::Scope>::exists());
}

// The deprecated functions have to keep working until they are removed
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
TEST_F(SceneRendererTest, StaticFunctionsUseTheDefaultInstance) {
  const kEn::Renderer::Scope scope;
  const mEn::Mat4 identity(1.F);
  kEn::Renderer::set_ambient({0.75F, 0.F, 0.F});
  kEn::Renderer::begin_scene({5.F, 0.F, 0.F}, identity, identity, device_->context());
  kEn::Renderer::prepare(*shader_);
  kEn::Renderer::submit(*shader_, *triangle_);
  kEn::Renderer::end_scene();
  expect_probe(target_->read_pixel<mEn::Vec4>(0, 0, 0), 0.75F, 5.F, 0.F);
  expect_probe(draw(kEn::Renderer::default_instance()), 0.75F, 5.F, 0.F);
}
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#elifdef _MSC_VER
#pragma warning(pop)
#endif

}  // namespace
