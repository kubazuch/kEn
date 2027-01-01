#include "imgui_layer.hpp"

#include <GLFW/glfw3.h>
#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_internal.h>
#include <implot/implot.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

#include <kEn/core/executable.hpp>
#include <kEn/core/layer.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/event/event.hpp>
#include <kEn/event/key_events.hpp>
#include <kEn/event/mouse_events.hpp>
#include <kEn/imgui/imgui_backend.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/util/utf8_path.hpp>

namespace kEn {

namespace {

/** @brief Returns true while the tab bar has to be drawn again to show the selected tab. */
bool is_changing(const ImGuiTabBar& tab_bar) {
  return tab_bar.NextSelectedTabId != 0 || tab_bar.ScrollingAnim != tab_bar.ScrollingTarget;
}

/** @brief Returns the time to the next blink; the rhythm is the one of ImGui::InputTextEx(). */
duration_t time_to_blink(const ImGuiInputTextState& state) {
  constexpr float kPeriod  = 1.2F;
  constexpr float kVisible = 0.8F;
  constexpr float kMinimum = 0.01F;  // not to spin if ImGui does not advance the animation

  // Negative after a key press, when the cursor stays visible for longer
  const float phase     = state.CursorAnim <= 0.0F ? state.CursorAnim : std::fmod(state.CursorAnim, kPeriod);
  const float remaining = (phase <= kVisible ? kVisible : kPeriod) - phase;
  return std::chrono::duration_cast<duration_t>(std::chrono::duration<float>(std::max(remaining, kMinimum)));
}

}  // namespace

ImguiLayer::ImguiLayer(Device& device, Window& window) : Layer("ImGuiLayer"), device_(&device), window_(&window) {
  dispatcher_.subscribe<MouseButtonPressedEvent>(KEN_BIND_EVENT_HANDLER(on_mouse_event));
  dispatcher_.subscribe<MouseButtonReleasedEvent>(KEN_BIND_EVENT_HANDLER(on_mouse_event));
  dispatcher_.subscribe<MouseMoveEvent>(KEN_BIND_EVENT_HANDLER(on_mouse_event));
  dispatcher_.subscribe<MouseScrollEvent>(KEN_BIND_EVENT_HANDLER(on_mouse_event));
  dispatcher_.subscribe<MouseDragEvent>(KEN_BIND_EVENT_HANDLER(on_mouse_event));

  dispatcher_.subscribe<KeyPressedEvent>(KEN_BIND_EVENT_HANDLER(on_keyboard_event));
  dispatcher_.subscribe<KeyReleasedEvent>(KEN_BIND_EVENT_HANDLER(on_keyboard_event));
  dispatcher_.subscribe<KeyTypedEvent>(KEN_BIND_EVENT_HANDLER(on_keyboard_event));
}

ImguiLayer::~ImguiLayer() = default;

// https://github.com/ocornut/imgui/wiki/Getting-Started#example-if-you-are-using-glfw--openglwebgl
void ImguiLayer::on_attach() {
  // Setup Dear ImGui context
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImPlot::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;    // Enable Keyboard Controls
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;        // Enable Docking
  io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;  // Don't change cursor automatically
  // io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;      // Enable Multi-Viewport / Platform Windows

  ini_file_      = util::path_to_utf8(executable_directory() / "imgui.ini");
  io.IniFilename = ini_file_.c_str();

  // Setup Dear ImGui style
  ImGui::StyleColorsDark();

  // Setup scaling
  const float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
  ImGuiStyle& style      = ImGui::GetStyle();
  style.ScaleAllSizes(main_scale);
  style.FontScaleDpi     = main_scale;  // Set initial font scale.
  io.ConfigDpiScaleFonts = true;  // [Experimental] Automatically overwrite style.FontScaleDpi in Begin() when Monitor
                                  // DPI changes. This will scale fonts but _NOT_ scale sizes/padding for now.
  io.ConfigDpiScaleViewports = true;  // [Experimental] Scale Dear ImGui and Platform Windows when Monitor DPI changes.

  // Setup renderer backend
  backend_ = ImguiBackend::create(*device_);
  backend_->init(window_->native_window());
}

void ImguiLayer::on_detach() {
  backend_->shutdown();
  backend_.reset();
  ImPlot::DestroyContext();
  ImGui::DestroyContext();
}

void ImguiLayer::on_imgui() {
  // static bool show = true;
  // if(show)
  // 	ImGui::ShowDemoWindow(&show); // Show demo window! :)
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
std::optional<duration_t> ImguiLayer::time_to_next_change() const {
  ImGuiContext& context = *ImGui::GetCurrentContext();

  if (context.DimBgRatio > 0.0F && context.DimBgRatio < 1.0F) {
    return duration_t::zero();
  }
  for (int i = 0; i < context.TabBars.GetMapSize(); ++i) {
    const ImGuiTabBar* tab_bar = context.TabBars.TryGetMapData(i);
    // The state of a tab bar that is not drawn does not advance
    if (tab_bar != nullptr && tab_bar->CurrFrameVisible == context.FrameCount && is_changing(*tab_bar)) {
      return duration_t::zero();
    }
  }

  const ImGuiInputTextState& text = context.InputTextState;
  if (context.IO.ConfigInputTextCursorBlink && context.ActiveId != 0 && context.ActiveId == text.ID) {
    return time_to_blink(text);
  }
  return std::nullopt;
}

bool ImguiLayer::on_event(BaseEvent& event) { return dispatcher_.dispatch(event); }

bool ImguiLayer::on_mouse_event(BaseEvent&) {  // NOLINT(readability-make-member-function-const)
  const ImGuiIO& io = ImGui::GetIO();
  return block_events_ && io.WantCaptureMouse;
}

bool ImguiLayer::on_keyboard_event(BaseEvent&) {  // NOLINT(readability-make-member-function-const)
  const ImGuiIO& io = ImGui::GetIO();
  return block_events_ && io.WantTextInput;
}

}  // namespace kEn
