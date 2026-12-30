#include "debug_layer.hpp"

#include <imgui/imgui.h>

#include <kEn/core/application.hpp>
#include <kEn/core/layer.hpp>

namespace kEn {

DebugLayer::DebugLayer(Application& app) : Layer("DebugLayer"), app_(&app) {}

void DebugLayer::on_imgui() {
  if (ImGui::Begin("DEBUG")) {
    ImGui::Text("FPS: %d", app_->fps());
    ImGui::Text("TPS: %d", app_->tps());
    bool vsync = app_->main_window().vsync();
    if (ImGui::Checkbox("VSync", &vsync)) {
      app_->main_window().set_vsync(vsync);
    }
  }
  ImGui::End();
}

}  // namespace kEn
