#include "imgui_frame.hpp"

#include <imgui/imgui.h>
#include <imguizmo/ImGuizmo.h>

#include <kEn/core/window.hpp>
#include <kEn/imgui/imgui_backend.hpp>

namespace kEn {

ImguiFrame::ImguiFrame(ImguiBackend& backend, const Window& window) : backend_(backend), window_(window) {
  backend_.new_frame();
  ImGui::NewFrame();
  ImGuizmo::BeginFrame();
}

ImguiFrame::~ImguiFrame() {
  ImGuiIO& io    = ImGui::GetIO();
  io.DisplaySize = ImVec2(static_cast<float>(window_.width()), static_cast<float>(window_.height()));

  ImGui::Render();
  backend_.render();
}

}  // namespace kEn
