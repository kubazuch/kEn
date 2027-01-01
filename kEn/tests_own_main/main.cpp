#include <cstdio>
#include <memory>

#include <kEn/core/application.hpp>
#include <kEn/core/layer.hpp>
#include <kEn/core/scoped_instance.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/renderer/device.hpp>

#include "../tests/hidden_windows.hpp"

namespace {

class ClosingLayer final : public kEn::Layer {
 public:
  explicit ClosingLayer(int& updates) : Layer("Closing"), updates_(&updates) {}

  void on_update(kEn::Timestep /*delta*/, kEn::Timestep /*time*/) override {
    ++*updates_;
    kEn::Application::instance().main_window().close();
  }

 private:
  int* updates_;
};

}  // namespace

int main() {
  if (kEn::Device::create_headless(kEn::Device::Api::OpenGL) == nullptr) {
    std::puts("no OpenGL 4.5 context");
    return KEN_REQUIRE_GL != 0 ? 1 : 77;
  }

  const HiddenWindows hidden_windows;
  int updates = 0;
  for (int run = 0; run < 2; ++run) {
    kEn::Application app({.window_width = 320, .window_height = 240});
    app.push_layer(std::make_unique<ClosingLayer>(updates));
    app.run();
  }
  return updates >= 2 && !kEn::ScopedInstance<kEn::Application>::exists() ? 0 : 1;
}
