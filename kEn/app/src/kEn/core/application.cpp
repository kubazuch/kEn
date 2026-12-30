#include "application.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <utility>

#include <kEn/core/assert.hpp>
#include <kEn/core/layer.hpp>
#include <kEn/core/profile.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/event/application_events.hpp>
#include <kEn/event/event.hpp>
#include <kEn/imgui/debug_layer.hpp>
#include <kEn/imgui/imgui_frame.hpp>
#include <kEn/imgui/imgui_layer.hpp>
#include <kEn/renderer/device.hpp>

namespace kEn {

namespace {

using std::chrono_literals::operator""ms;
using std::chrono_literals::operator""s;

// ImGui needs a few frames to settle after an event, and an update has to see every event before the loop sleeps
constexpr int kAwakeFrames = 3;
constexpr int kAwakeTicks  = 2;

// After an event: menus and tooltips open up to half a second later, and ImGuizmo turns its view cube over 40 frames
constexpr auto kAwakeTimeAfterEvent  = 1s;
constexpr int kAwakeFramesAfterEvent = 45;

constexpr auto kCounterPeriod = 1s;

// The system may end a timed wait early by about this much; that is not an event
constexpr auto kWaitTolerance = 2ms;

duration_t tick_duration(double tick_rate) {
  KEN_CORE_ASSERT(tick_rate > 0.0, "The tick rate must be positive");
  return std::chrono::duration_cast<duration_t>(std::chrono::duration<double>(1.0 / tick_rate));
}

std::unique_ptr<Window> create_window(const ApplicationSpec& spec) {
  WindowProperties properties{spec.title, spec.window_width, spec.window_height};
  properties.opengl_debug_context = (spec.api == Device::Api::OpenGL && spec.enable_debug);
  return std::make_unique<Window>(properties);
}

}  // namespace

Application::Application(ApplicationSpec spec)
    : spec_(std::move(spec)), tick_time_(tick_duration(spec_.tick_rate)), window_(create_window(spec_)) {
  KEN_PROFILE_THREAD("Main");

  window_->set_event_handler([this](auto& event) { window_event_handler(event); });

  dispatcher_.subscribe(this, &Application::on_window_close);
  dispatcher_.subscribe(this, &Application::on_window_resize);

  device_ = Device::create(spec_.api, window_->native_window(), spec_.enable_debug);
  window_->set_vsync(true);

  auto imgui_layer = std::make_unique<ImguiLayer>(*device_, *window_);
  imgui_layer_     = imgui_layer.get();
  push_overlay(std::move(imgui_layer));
  if (spec_.enable_debug) {
    push_overlay(std::make_unique<DebugLayer>(*this));
  }
}

Application::~Application() = default;

void Application::push_layer(std::unique_ptr<Layer> layer) { layer_stack_.push_layer(std::move(layer)); }

void Application::push_overlay(std::unique_ptr<Layer> overlay) { layer_stack_.push_overlay(std::move(overlay)); }

void Application::request_redraw() {
  if (!redraw_requested_.exchange(true)) {
    Window::wake_up();
  }
}

void Application::stay_awake() {
  awake_frames_ = std::max(awake_frames_, kAwakeFrames);
  awake_ticks_  = kAwakeTicks;
}

void Application::stay_awake_after_event() {
  stay_awake();
  awake_frames_ = kAwakeFramesAfterEvent;
  awake_until_  = std::chrono::steady_clock::now() + kAwakeTimeAfterEvent;
}

bool Application::is_awake() const {
  return spec_.frame_mode == FrameMode::Continuous || awake_frames_ > 0 || awake_ticks_ > 0 ||
         std::chrono::steady_clock::now() < awake_until_;
}

bool Application::process_events(std::chrono::steady_clock::time_point counters_due) {
  // A request made after this line wakes wait_events() up
  if (redraw_requested_.exchange(false) || window_->has_held_input()) {
    stay_awake();
  }

  if (is_awake()) {
    KEN_PROFILE_SCOPE("Application::poll_events");
    window_->poll_events();
    return false;
  }

  KEN_PROFILE_SCOPE("Application::wait_events");
  const auto frame_due = spec_.enable_debug ? std::min(counters_due, imgui_due_) : imgui_due_;
  if (frame_due == std::chrono::steady_clock::time_point::max()) {
    window_->wait_events();
    stay_awake();
    return true;
  }

  window_->wait_events(frame_due - std::chrono::steady_clock::now() + kWaitTolerance);
  if (std::chrono::steady_clock::now() + kWaitTolerance < frame_due) {
    stay_awake();
  }  // else one frame is enough; an event that came at the same time keeps the loop awake by itself
  return true;
}

void Application::schedule_imgui_frame() {
  imgui_due_ = std::chrono::steady_clock::time_point::max();
  if (spec_.frame_mode == FrameMode::Continuous || minimized_) {
    return;
  }

  if (const auto delay = imgui_layer_->time_to_next_change(); delay == duration_t::zero()) {
    stay_awake();
  } else if (delay) {
    imgui_due_ = std::chrono::steady_clock::now() + *delay;
  }
}

void Application::run() {
  using clock = std::chrono::steady_clock;
  duration_t lag{};
  auto previous_time = clock::now();
  auto counted_since = previous_time;

  size_t frames = 0;
  size_t ticks  = 0;

  stay_awake();
  while (running_) {
    if (process_events(counted_since + kCounterPeriod)) {
      previous_time = clock::now();
    }

    const auto current_time = clock::now();
    const auto delta        = current_time - previous_time;
    previous_time           = current_time;

    lag += std::chrono::duration_cast<duration_t>(delta);

    while (lag >= tick_time_) {
      update();

      lag -= tick_time_;
      time_ += tick_time_;
      ++ticks;
      awake_ticks_ = std::max(awake_ticks_ - 1, 0);
    }

    ++frames;
    if (const auto elapsed = current_time - counted_since; elapsed >= kCounterPeriod) {
      const double seconds = std::chrono::duration<double>(elapsed).count();

      fps_          = static_cast<uint16_t>(std::lround(static_cast<double>(frames) / seconds));
      tps_          = static_cast<uint16_t>(std::lround(static_cast<double>(ticks) / seconds));
      frames        = 0;
      ticks         = 0;
      counted_since = current_time;
    }

    render(std::chrono::duration<double>(lag).count() / std::chrono::duration<double>(tick_time_).count());
    awake_frames_ = std::max(awake_frames_ - 1, 0);
    schedule_imgui_frame();
    KEN_PROFILE_FRAME();
  }
}

void Application::update() {
  KEN_PROFILE_FUNCTION();
  for (const auto& layer : layer_stack_) {
    KEN_PROFILE_SCOPE_DYNAMIC(layer->name().c_str());
    layer->on_update(Timestep{tick_time_}, Timestep{time_});
  }
}

void Application::render(double alpha) {
  KEN_PROFILE_FUNCTION();
  if (!minimized_) {
    {
      KEN_PROFILE_GPU_SCOPE("Render");
      for (const auto& layer : layer_stack_) {
        KEN_PROFILE_SCOPE_DYNAMIC(layer->name().c_str());
        layer->on_render(alpha);
      }
    }

    {
      KEN_PROFILE_SCOPE("ImGui");
      KEN_PROFILE_GPU_SCOPE("ImGui");
      const ImguiFrame frame(imgui_layer_->backend(), *window_);

      for (const auto& layer : layer_stack_) {
        KEN_PROFILE_SCOPE_DYNAMIC(layer->name().c_str());
        layer->on_imgui();
      }
    }
  }

  device_->swap_buffers();
}

void Application::window_event_handler(BaseEvent& e) {
  stay_awake_after_event();
  if (dispatcher_.dispatch(e)) {
    return;
  }

  for (const auto& it : std::ranges::reverse_view(layer_stack_)) {
    if (it->on_event(e)) {
      break;
    }
  }
}

bool Application::on_window_close(WindowCloseEvent& /*e*/) {
  running_ = false;
  return true;
}

bool Application::on_window_resize(WindowResizeEvent& e) {
  if (e.width() == 0 || e.height() == 0) {
    minimized_ = true;
    return true;
  }

  minimized_ = false;
  device_->context().set_viewport(0, 0, e.width(), e.height());
  return false;
}
}  // namespace kEn
