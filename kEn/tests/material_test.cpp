#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <mEn/fwd.hpp>

#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/framebuffer.hpp>
#include <kEn/renderer/material.hpp>
#include <kEn/renderer/phong.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>
#include <kEn/renderer/texture_format.hpp>
#include <kEn/renderer/vertex_input.hpp>
#include <kEn/scene/assets/mesh.hpp>
#include <kEn/scene/assets/model.hpp>

namespace {

constexpr std::string_view kVertexSource = R"(#version 450 core
void main() { gl_Position = vec4(vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0), 0.0, 1.0); }
)";

// What an application defines on its own, without a change to the engine
constexpr kEn::MaterialParam<float> kSigma{.name = "u_Sigma", .value = 4.F};
constexpr kEn::MaterialParam<mEn::Vec3> kTint{.name = "u_Tint"};
constexpr kEn::MaterialParam<mEn::Mat3> kTurn{.name = "u_Turn"};
constexpr kEn::MaterialParam<bool> kFlag{.name = "u_Flag"};
constexpr kEn::MaterialTexture kThickness{.sampler = "u_Thickness", .present = "u_HasThickness"};

constexpr std::string_view kBlock = R"(
layout(std140) uniform Material { float u_Sigma; vec3 u_Tint; mat3 u_Turn; bool u_Flag; bool u_HasThickness; };
layout(binding = 3) uniform sampler2D u_Thickness;
)";

class MaterialTest : public ::testing::Test {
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

    static constexpr std::array<std::uint32_t, 3> kIndices = {0, 1, 2};
    triangle_                                              = device_->create_vertex_input();
    triangle_->set_index_buffer(
        device_->create_buffer({.size = sizeof(kIndices), .bind_flags = kEn::BufferBind::Index}, kIndices.data()));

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

  std::shared_ptr<kEn::Shader> shader(std::string_view declarations, std::string_view color) {
    std::string source = "#version 450 core\nlayout(location = 0) out vec4 o_Color;\n";
    source.append(declarations).append("void main() { o_Color = ").append(color).append("; }\n");
    return device_->create_shader("material_probe", kVertexSource, source);
  }

  /** @brief Draws with the material over the whole target and returns what the shader computed. */
  mEn::Vec4 draw(const kEn::Material& material, const kEn::Shader& shader) {
    auto& context = device_->context();
    material.apply(shader, context);
    context.set_shader(shader);
    context.set_vertex_input(*triangle_);
    context.draw_indexed(3, 0, 0, kEn::RenderMode::Triangles);
    return target_->read_pixel<mEn::Vec4>(0, 0, 0);
  }

  std::shared_ptr<kEn::Texture> texture(std::uint8_t red) {
    const std::array<std::uint8_t, 4> pixel = {red, 0, 0, 255};
    auto result =
        device_->create_texture(kEn::TextureDesc::texture_2d(1, 1, kEn::TextureFormat::RGBA8), kEn::SamplerDesc{});
    result->set_data(std::as_bytes(std::span(pixel)));
    return result;
  }

  std::unique_ptr<kEn::Device> device_;
  std::unique_ptr<kEn::VertexInput> triangle_;
  std::shared_ptr<kEn::Framebuffer> target_;
};

void expect_color(const mEn::Vec4& color, const mEn::Vec4& expected) {
  EXPECT_FLOAT_EQ(color.x, expected.x);
  EXPECT_FLOAT_EQ(color.y, expected.y);
  EXPECT_FLOAT_EQ(color.z, expected.z);
  EXPECT_FLOAT_EQ(color.w, expected.w);
}

TEST_F(MaterialTest, ApplicationsDefineParametersOfAnyType) {
  const auto probe = shader(kBlock, "vec4(u_Turn * u_Tint, u_Flag ? u_Sigma : -1.0)");

  kEn::Material material;
  EXPECT_FLOAT_EQ(material.get(kSigma), 4.F);
  material.set(kFlag, true);
  material.set(kSigma, 2.F);
  material.set(kTint, {1.F, 2.F, 3.F});
  material.set(kTurn, mEn::Mat3({0.F, 1.F, 0.F}, {0.F, 0.F, 1.F}, {1.F, 0.F, 0.F}));
  EXPECT_FLOAT_EQ(material.get(kSigma), 2.F);
  expect_color(draw(material, *probe), {3.F, 1.F, 2.F, 2.F});

  // A change after the first draw reaches the GPU
  material.set(kSigma, 8.F);
  expect_color(draw(material, *probe), {3.F, 1.F, 2.F, 8.F});
}

TEST_F(MaterialTest, MaterialsDoNotAffectEachOther) {
  const auto probe = shader(kBlock, "vec4(u_Sigma, u_Tint.x, u_HasThickness, texture(u_Thickness, vec2(0.5)).r)");

  kEn::Material first;
  first.set(kSigma, 2.F);
  first.set(kThickness, texture(255));
  kEn::Material second;
  second.set(kTint, mEn::Vec3(5.F));

  expect_color(draw(first, *probe), {2.F, 0.F, 1.F, 1.F});
  const mEn::Vec4 other = draw(second, *probe);
  EXPECT_FLOAT_EQ(other.x, 0.F);
  EXPECT_FLOAT_EQ(other.y, 5.F);
  EXPECT_FLOAT_EQ(other.z, 0.F);
  expect_color(draw(first, *probe), {2.F, 0.F, 1.F, 1.F});

  first.set(kThickness, nullptr);
  EXPECT_EQ(first.get(kThickness), nullptr);
  EXPECT_FLOAT_EQ(draw(first, *probe).z, 0.F);
}

TEST_F(MaterialTest, OneMaterialServesShadersWithDifferentLayouts) {
  const auto probe = shader(kBlock, "vec4(u_Sigma)");
  const auto packed =
      shader("layout(std140) uniform Material { vec3 u_Tint; float u_Sigma; };", "vec4(u_Tint, u_Sigma)");
  const auto other = shader("", "vec4(0.25)");

  kEn::Material material;
  material.set(kSigma, 2.F);
  material.set(kTint, {1.F, 3.F, 5.F});
  for (int i = 0; i < 2; ++i) {
    expect_color(draw(material, *probe), mEn::Vec4(2.F));
    expect_color(draw(material, *packed), {1.F, 3.F, 5.F, 2.F});
    expect_color(draw(material, *other), mEn::Vec4(0.25F));
    material.set(kSigma, 2.F);
  }
}

TEST_F(MaterialTest, CopiesAreIndependent) {
  const auto probe = shader(kBlock, "vec4(u_Sigma)");
  kEn::Material original;
  original.set(kSigma, 2.F);
  expect_color(draw(original, *probe), mEn::Vec4(2.F));

  kEn::Material copy = original;
  copy.set(kSigma, 3.F);
  expect_color(draw(copy, *probe), mEn::Vec4(3.F));
  expect_color(draw(original, *probe), mEn::Vec4(2.F));

  original = copy;
  copy.set(kSigma, 4.F);
  expect_color(draw(original, *probe), mEn::Vec4(3.F));
  expect_color(draw(copy, *probe), mEn::Vec4(4.F));
}

TEST_F(MaterialTest, ShadersCreatedOneAfterAnotherAreNotMixedUp) {
  kEn::Material material;
  material.set(kSigma, 2.F);
  material.set(kTint, {7.F, 0.F, 0.F});
  // New shaders often get the address of the one destroyed before them
  for (int i = 0; i < 20; ++i) {
    const bool sigma_first = i % 2 == 0;
    const auto probe       = shader(sigma_first ? "layout(std140) uniform Material { float u_Sigma; vec3 u_Tint; };"
                                                : "layout(std140) uniform Material { vec3 u_Tint; float u_Sigma; };",
                                    "vec4(u_Sigma, u_Tint)");
    expect_color(draw(material, *probe), {2.F, 7.F, 0.F, 0.F});
  }
}

TEST_F(MaterialTest, PhongMaterialHasTheLayoutOfTheEngineShader) {
  const auto probe = device_->create_shader("phong_probe");

  kEn::Material material = kEn::phong::material();
  expect_color(draw(material, *probe), {0.5F, 0.5F, 0.5F, 50.F});

  material.set(kEn::phong::kDiffuse, 0.25F);
  material.set(kEn::phong::kHeightMap, texture(255));
  expect_color(draw(material, *probe), {0.5F, 0.25F, 0.5F, -50.F});
}

TEST_F(MaterialTest, MeshesWithTheSameMaterialShareIt) {
  const kEn::Model model(*device_, "two_parts.obj");
  const auto meshes = model.opaque_meshes();
  ASSERT_EQ(meshes.size(), 2U);
  EXPECT_EQ(meshes[0].material, meshes[1].material);
  EXPECT_FLOAT_EQ(meshes[0].material->get(kEn::phong::kShininess), 20.F);
}

}  // namespace
