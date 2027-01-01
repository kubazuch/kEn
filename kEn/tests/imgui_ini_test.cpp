#include <gtest/gtest.h>
#include <imgui/imgui.h>

#include <kEn/core/application.hpp>
#include <kEn/core/executable.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/util/utf8_path.hpp>

#include "hidden_windows.hpp"

namespace {

TEST(ImguiIni, LiesNextToTheExecutable) {
  if (kEn::Device::create_headless(kEn::Device::Api::OpenGL) == nullptr) {
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
  }

  const HiddenWindows hidden_windows;
  const kEn::Application app({.window_width = 320, .window_height = 240});
  EXPECT_STREQ(ImGui::GetIO().IniFilename, kEn::util::path_to_utf8(kEn::executable_directory() / "imgui.ini").c_str());
  ImGui::GetIO().IniFilename = nullptr;  // not to leave a file behind
}

}  // namespace
