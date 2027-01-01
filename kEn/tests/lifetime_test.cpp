#include <gtest/gtest.h>
#include <imgui/imgui.h>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include <kEn/core/application.hpp>
#include <kEn/core/input/input.hpp>
#include <kEn/core/input/key_codes.hpp>
#include <kEn/core/layer.hpp>
#include <kEn/core/layer_stack.hpp>
#include <kEn/core/scoped_instance.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/scene/assets/model.hpp>
#include <kEn/scene/game_object.hpp>

#include "hidden_windows.hpp"

namespace {

/** @brief Records its name when it is detached. */
class RecordingLayer final : public kEn::Layer {
 public:
  RecordingLayer(const std::string& name, std::vector<std::string>& detached) : Layer(name), detached_(&detached) {}

  void on_detach() override { detached_->push_back(name()); }

 private:
  std::vector<std::string>* detached_;
};

/** @brief Uses every engine-wide service, closes the window on the first update and checks what is alive on detach. */
class ProbeLayer final : public kEn::Layer {
 public:
  explicit ProbeLayer(std::weak_ptr<kEn::Model>& model) : model_(&model) {}

  void on_attach() override {
    ImGui::GetIO().IniFilename = nullptr;
    kEn::device().files().mount(KEN_TEST_ASSETS);
    *model_ = kEn::Model::load("triangle.obj");
    EXPECT_EQ(model_->lock(), kEn::Model::load("triangle.obj"));
  }
  void on_update(kEn::Timestep /*delta*/, kEn::Timestep /*time*/) override {
    EXPECT_FALSE(kEn::input::is_key_pressed(kEn::Key::f12));
    kEn::Application::instance().main_window().close();
  }
  void on_detach() override {
    EXPECT_NE(ImGui::GetCurrentContext(), nullptr);
    EXPECT_FALSE(model_->expired());
    EXPECT_NE(kEn::Application::instance().main_window().native_window(), nullptr);
  }

 private:
  std::weak_ptr<kEn::Model>* model_;
};

TEST(Lifetime, LayersDetachInReverseOrderWithOverlaysLast) {
  std::vector<std::string> detached;
  {
    kEn::LayerStack stack;
    stack.push_overlay(std::make_unique<RecordingLayer>("overlay 1", detached));
    stack.push_overlay(std::make_unique<RecordingLayer>("overlay 2", detached));
    stack.push_layer(std::make_unique<RecordingLayer>("layer 1", detached));
    stack.push_layer(std::make_unique<RecordingLayer>("layer 2", detached));
  }
  EXPECT_EQ(detached, (std::vector<std::string>{"layer 2", "layer 1", "overlay 2", "overlay 1"}));
}

TEST(Lifetime, ApplicationsCanFollowEachOther) {
  if (kEn::Device::create_headless(kEn::Device::Api::OpenGL) == nullptr) {
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
  }

  const HiddenWindows hidden_windows;
  for (int run = 0; run < 2; ++run) {
    std::weak_ptr<kEn::Model> model;
    {
      kEn::Application app({.window_width = 320, .window_height = 240, .enable_debug = true});
      app.push_layer(std::make_unique<ProbeLayer>(model));
      app.push_overlay(std::make_unique<ProbeLayer>(model));
      app.run();
    }
    EXPECT_TRUE(model.expired());
    EXPECT_FALSE(kEn::ScopedInstance<kEn::Application>::exists());
    EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);
  }
}

/** @brief Exits while one GameObject has static storage and another one is never destroyed. */
[[noreturn]] void exit_with_live_objects() {
  static const kEn::GameObject kStaticObject;
  alignas(kEn::GameObject) static std::array<std::byte, sizeof(kEn::GameObject)> storage;
  std::construct_at(reinterpret_cast<kEn::GameObject*>(storage.data()));  // NOLINT(*-reinterpret-cast)
  std::exit(0);                                                           // NOLINT(concurrency-mt-unsafe)
}

// The registry reports live objects from its destructor, so the logger has to be destroyed after it.
TEST(LifetimeDeathTest, ExitWithLiveGameObjects) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  EXPECT_EXIT(exit_with_live_objects(), ::testing::ExitedWithCode(0), "");
}

}  // namespace
