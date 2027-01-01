#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <kEn/renderer/device.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/shader_library.hpp>
#include <kEn/scene/assets/model.hpp>
#include <kEn/util/utf8_path.hpp>
#include <kEn/util/virtual_file_system.hpp>

#include <platform/opengl/glsl_preprocessor.hpp>

#include "temporary_directory.hpp"

namespace {

constexpr std::array kEngineFiles = {
    kEn::EmbeddedFile{.path = "shaders/light.glsl", .content = "#pragma once\n#include \"material\"\nengine light\n"},
    kEn::EmbeddedFile{.path = "shaders/material.glsl", .content = "#pragma once\nengine material\n"},
};

class GlslPreprocessor : public ::testing::Test {
 protected:
  GlslPreprocessor() {
    files_.mount(kEngineFiles);
    files_.mount(app_.path());
  }

  void write(const std::filesystem::path& path, std::string_view content) const { app_.write(path, content); }

  [[nodiscard]] kEn::PreprocessedGlsl preprocess(const std::filesystem::path& path) const {
    return kEn::preprocess_glsl(files_, files_.find(path).value());
  }

  /** @brief Returns the lines that are neither empty nor directives, each followed by '|'. */
  static std::string text_of(const std::string& source) {
    std::string result;
    std::istringstream input(source);
    for (std::string line; std::getline(input, line);) {
      if (!line.empty() && !line.starts_with('#')) {
        result += line + "|";
      }
    }
    return result;
  }

  [[nodiscard]] std::string text(const std::filesystem::path& path) const { return text_of(preprocess(path).source); }

 private:
  TemporaryDirectory app_;
  kEn::VirtualFileSystem files_;
};

TEST_F(GlslPreprocessor, EngineFilesAreIncludedWithOrWithoutExtension) {
  write("shaders/a.frag", "#include \"light\"\nmain\n");
  write("shaders/b.frag", "#include \"light.glsl\"\nmain\n");
  EXPECT_EQ(text("shaders/a.frag"), "engine material|engine light|main|");
  EXPECT_EQ(text("shaders/b.frag"), text("shaders/a.frag"));
}

TEST_F(GlslPreprocessor, AnAppFileReplacesWhatAnEngineFileIncludes) {
  write("shaders/material.glsl", "app material\n");
  write("shaders/a.frag", "#include \"light\"\nmain\n");
  EXPECT_EQ(text("shaders/a.frag"), "app material|engine light|main|");
}

TEST_F(GlslPreprocessor, AnAppFileCanExtendTheEngineFileItOverrides) {
  write("shaders/light.glsl", "#pragma once\n#include \"light.glsl\"\napp light\n");
  write("shaders/a.frag", "#include \"light\"\n#include \"light\"\nmain\n");
  EXPECT_EQ(text("shaders/a.frag"), "engine material|engine light|app light|main|");
}

TEST_F(GlslPreprocessor, FilesNextToTheIncludingOneComeFirst) {
  write("shaders/common.glsl", "outer\n");
  write("shaders/sub/common.glsl", "inner\n");
  write("shaders/sub/a.frag", "#include \"common.glsl\"\n#include \"../common.glsl\"\n#include \"material\"\n");
  EXPECT_EQ(text("shaders/sub/a.frag"), "inner|outer|engine material|");
}

TEST_F(GlslPreprocessor, CircularAndMissingIncludesAreLeftOut) {
  write("shaders/a.glsl", "#include \"b.glsl\"\na\n");
  write("shaders/b.glsl", "#include \"a.glsl\"\nb\n");
  write("shaders/c.glsl", "#include \"missing.glsl\"\n#include \"c.glsl\"\nc\n");
  EXPECT_EQ(text("shaders/a.glsl"), "b|a|");
  EXPECT_EQ(text("shaders/c.glsl"), "c|");
}

TEST_F(GlslPreprocessor, LineNumbersMatchTheFiles) {
  write("shaders/part.glsl", "#version 330\r\n#pragma once\r\npart line 3\r\n");
  write("shaders/a.frag", "#version 450\n#pragma once\n#include \"part.glsl\"\nroot line 4\n#include \"light\"\n");
  const auto [source, names] = preprocess("shaders/a.frag");

  EXPECT_EQ(names, (std::vector<std::string>{"a.frag", "part.glsl", "<kEn>/light.glsl", "<kEn>/material.glsl"}));

  // Follow the #line directives as a compiler does
  std::istringstream input(source);
  std::string file   = "0";
  int number         = 1;
  int checked        = 0;
  const auto expects = [&](std::string_view expected_file, int expected_number) {
    EXPECT_EQ(file, expected_file);
    EXPECT_EQ(number, expected_number);
    ++checked;
  };
  for (std::string line; std::getline(input, line); ++number) {
    if (line.starts_with("#line")) {
      std::istringstream directive(line.substr(5));
      directive >> number >> file;
      --number;
    } else if (line == "part line 3") {
      expects("1", 3);
    } else if (line == "root line 4") {
      expects("0", 4);
    } else if (line == "engine light") {
      expects("2", 3);
    } else if (line == "engine material") {
      expects("3", 2);
    }
  }
  EXPECT_EQ(checked, 4);
}

constexpr std::string_view kVertexSource = "#version 450\nvoid main() { gl_Position = vec4(0.0); }\n";

class ShaderFiles : public ::testing::Test {
 protected:
  void SetUp() override {
    device_ = kEn::Device::create_headless(kEn::Device::Api::OpenGL);
    if (device_ != nullptr) {
      device_->files().mount(app_.path());
      return;
    }
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
  }

  [[nodiscard]] kEn::Device& device() const { return *device_; }
  [[nodiscard]] const TemporaryDirectory& app() const { return app_; }

 private:
  TemporaryDirectory app_;
  std::unique_ptr<kEn::Device> device_;
};

TEST_F(ShaderFiles, AnAppExtendsTheLightsOfTheEngine) {
  app().write("shaders/material.glsl", "#pragma once\n#include \"material\"\nconst float kThickness = 2.0;\n");
  app().write("shaders/light.glsl",
              "#pragma once\n#include \"light\"\n"
              "vec2 thick_light(vec3 dir, vec3 normal) { return kThickness * calc_light(dir, normal, normal); }\n");
  app().write("shaders/lit.vert", kVertexSource);
  app().write("shaders/lit.frag",
              "#version 450\n#include \"light\"\nout vec4 color;\nuniform material u_Material;\nuniform vec3 u_Dir;\n"
              "void main() { color = vec4(thick_light(u_Dir, u_Material.surface_color), 0.0, 1.0); }\n");

  const auto shader = device().create_shader("lit");
  EXPECT_NE(shader->native_handle(), 0U);
  EXPECT_EQ(shader->name(), "lit");
}

TEST_F(ShaderFiles, AMissingShaderIsReported) {
  EXPECT_THROW(static_cast<void>(device().create_shader("missing")), std::runtime_error);
  EXPECT_THROW(static_cast<void>(device().create_compute_shader("missing")), std::runtime_error);
  app().write("shaders/half.vert", kVertexSource);
  EXPECT_THROW(static_cast<void>(device().create_shader("half")), std::runtime_error);
}

TEST_F(ShaderFiles, TheLibrarySharesProgramsWithEqualPathAndStages) {
  app().write("shaders/plain.vert", kVertexSource);
  app().write("shaders/plain.frag", "#version 450\nout vec4 color;\nvoid main() { color = vec4(1.0); }\n");
  app().write("shaders/plain.geom",
              "#version 450\nlayout(points) in;\nlayout(points, max_vertices = 1) out;\n"
              "void main() { gl_Position = gl_in[0].gl_Position; EmitVertex(); }\n");
  app().write("shaders/plain.comp", "#version 450\nlayout(local_size_x = 1) in;\nvoid main() {}\n");

  auto& library       = device().shaders();
  const auto plain    = library.load("plain");
  const auto geometry = library.load("plain", {.stages = {kEn::ShaderStage::Geometry}});
  const auto compute  = library.load_compute("plain");
  EXPECT_EQ(library.load("./plain"), plain);
  EXPECT_EQ(library.load("plain", {.stages = {kEn::ShaderStage::Geometry}}), geometry);
  EXPECT_EQ(library.load_compute("plain"), compute);
  EXPECT_NE(plain, geometry);
  EXPECT_NE(plain, compute);
  EXPECT_NE(device().create_shader("plain"), plain);

  library.clear();
  EXPECT_NE(library.load("plain"), plain);
  EXPECT_THROW(static_cast<void>(library.load("missing")), std::runtime_error);
}

TEST_F(ShaderFiles, ModelsAndTexturesLoadFromAnyDirectory) {
  const auto directory = kEn::util::path_from_utf8("za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 \xE6\x97\xA5\xE6\x9C\xAC");
  const TemporaryDirectory parent;
  // The smallest TGA: 18 bytes of header (2x1 texels, 24 bits) and the texels
  constexpr std::array<char, 24> kImage = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 1, 0, 24, 0, 1, 2, 3, 4, 5, 6};
  parent.write(directory / "textures/two.tga", {kImage.data(), kImage.size()});
  parent.write(directory / "models/two.tga", {kImage.data(), kImage.size()});
  parent.write(directory / "models/triangle.mtl", "newmtl m\nmap_Kd two.tga\n");
  parent.write(directory / "models/triangle.obj",
               "mtllib triangle.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nusemtl m\nf 1/1 2/2 3/3\n");
  device().files().mount(parent.path() / directory);

  const auto texture = device().create_texture("textures/two.tga");
  EXPECT_EQ(texture->width(), 2U);
  EXPECT_EQ(device().create_texture("assets/textures/two.tga"), texture);

  const kEn::Model model(device(), "triangle.obj");
  ASSERT_EQ(model.opaque_meshes().size() + model.transparent_meshes().size(), 1U);
}

}  // namespace
