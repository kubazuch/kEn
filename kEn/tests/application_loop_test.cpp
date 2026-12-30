#include <GLFW/glfw3.h>
#include <gtest/gtest.h>
#include <imgui/imgui.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <stop_token>
#include <thread>
#include <utility>

#include <kEn/core/application.hpp>
#include <kEn/core/glfw_library.hpp>
#include <kEn/core/layer.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/renderer/device.hpp>

namespace {

using std::chrono_literals::operator""ms;
using std::chrono_literals::operator""s;

/** @brief Counts frames and ticks, and closes the window when another thread asks for it. */
class CountingLayer final : public kEn::Layer {
 public:
  struct Counters {
    std::atomic<int> frames = 0;
    std::atomic<int> ticks  = 0;
    std::atomic<bool> close = false;
  };

  explicit CountingLayer(Counters& counters, std::function<void(kEn::Timestep)> on_tick = {})
      : Layer("Counting"), counters_(&counters), on_tick_(std::move(on_tick)) {}

  void on_attach() override { ImGui::GetIO().IniFilename = nullptr; }

  void on_update(kEn::Timestep delta, kEn::Timestep /*time*/) override {
    ++counters_->ticks;
    if (on_tick_) {
      on_tick_(delta);
    }
    close_if_asked();  // here too: nothing is rendered while the window is minimized
  }

  void on_render(double /*alpha*/) override {
    ++counters_->frames;
    close_if_asked();
  }

 private:
  void close_if_asked() const {
    if (counters_->close) {
      kEn::Application::instance().main_window().close();
    }
  }

  Counters* counters_;
  std::function<void(kEn::Timestep)> on_tick_;
};

class ApplicationLoop : public ::testing::Test {
 protected:
  void SetUp() override {
    if (kEn::Device::create_headless(kEn::Device::Api::OpenGL) != nullptr) {
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);  // the mouse and the window manager must not wake the loop
      return;
    }
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
  }

  void TearDown() override {
    if (glfw_.available()) {
      glfwDefaultWindowHints();
    }
  }

  /** @brief Runs @p app while @p script runs on another thread, then closes it. */
  void run_with(kEn::Application& app, const std::function<void()>& script) {
    std::thread driver([&] {
      script();
      counters_.close = true;
      app.request_redraw();
    });
    app.run();
    driver.join();
  }

  /** @brief Watches for @p duration and returns the longest time in which no frame was drawn. */
  std::chrono::milliseconds time_without_frames(std::chrono::milliseconds duration) const {
    using clock      = std::chrono::steady_clock;
    const auto start = clock::now();
    auto last_change = start;
    auto longest     = clock::duration::zero();
    int frames       = counters_.frames;
    while (clock::now() - start < duration) {
      std::this_thread::sleep_for(2ms);
      const auto now = clock::now();
      if (const int current = counters_.frames; current != frames) {
        frames      = current;
        last_change = now;
      }
      longest = std::max(longest, now - last_change);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(longest);
  }

  CountingLayer::Counters counters_;

 private:
  kEn::GlfwLibrary glfw_;  // keeps the window hints
};

TEST_F(ApplicationLoop, UsesTheRequestedTickRate) {
  kEn::Application app({.window_width = 320, .window_height = 240, .tick_rate = 200.0});
  EXPECT_EQ(app.tick_time(), 5ms);

  app.push_layer(std::make_unique<CountingLayer>(counters_, [&](kEn::Timestep delta) {
    EXPECT_EQ(delta.duration(), 5ms);
    if (counters_.ticks == 20) {
      app.main_window().close();
    }
  }));
  app.run();
  EXPECT_GE(counters_.ticks, 20);
}

TEST_F(ApplicationLoop, SleepsUntilAnotherThreadRequestsARedraw) {
  using clock = std::chrono::steady_clock;

  // One tick per millisecond, so that ticks measure the simulated time
  kEn::Application app(
      {.window_width = 320, .window_height = 240, .tick_rate = 1000.0, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_));

  auto rest      = 0ms;
  auto elapsed   = 0ms;
  int new_ticks  = 0;
  int new_frames = 0;
  run_with(app, [&] {
    std::this_thread::sleep_for(500ms);  // start up
    // On a desktop the mouse or a focus change may rightly wake the window, so wait for it to be left alone
    for (int attempt = 0; attempt < 10 && rest < 300ms; ++attempt) {
      const auto start       = clock::now();
      const int ticks_before = counters_.ticks;
      rest                   = time_without_frames(500ms);

      const int frames_before = counters_.frames;
      app.request_redraw();
      std::this_thread::sleep_for(300ms);
      new_frames = counters_.frames - frames_before;
      new_ticks  = counters_.ticks - ticks_before;
      elapsed    = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start);
    }
  });

  EXPECT_GE(rest, 300ms);
  EXPECT_GE(new_frames, 3);
  EXPECT_GE(new_ticks, 2);
  EXPECT_LE(std::chrono::milliseconds(new_ticks), elapsed - rest + 100ms);  // the time asleep is not simulated
}

TEST_F(ApplicationLoop, AnimationsKeepTheLoopRunning) {
  kEn::Application app({.window_width = 320, .window_height = 240, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_, [&](kEn::Timestep /*delta*/) { app.request_redraw(); }));

  run_with(app, [] { std::this_thread::sleep_for(1s); });
  EXPECT_GE(counters_.ticks, 30);
}

TEST_F(ApplicationLoop, CountersStayCurrentWhileTheDebugOverlayIsShown) {
  kEn::Application app(
      {.window_width = 320, .window_height = 240, .enable_debug = true, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_, [&](kEn::Timestep /*delta*/) {
    if (counters_.ticks < 90) {
      app.request_redraw();
    }
  }));
  int idle_frames = 0;
  run_with(app, [&] {
    while (counters_.ticks < 90) {
      std::this_thread::sleep_for(5ms);
    }
    std::this_thread::sleep_for(500ms);
    const int before = counters_.frames;
    std::this_thread::sleep_for(3s);
    idle_frames = counters_.frames - before;
  });
  EXPECT_GE(idle_frames, 2);
  EXPECT_LE(idle_frames, 4);
  EXPECT_LE(app.fps(), 5);
}

/** @brief Runs a function in every ImGui frame, in a window of its own. */
class WidgetLayer final : public kEn::Layer {
 public:
  explicit WidgetLayer(std::function<void()> widgets) : Layer("Widgets"), widgets_(std::move(widgets)) {}

  void on_imgui() override {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({320, 240});
    ImGui::Begin("Widgets", nullptr, ImGuiWindowFlags_NoDecoration);
    widgets_();
    ImGui::End();
  }

 private:
  std::function<void()> widgets_;
};

TEST_F(ApplicationLoop, ATabSelectedFromCodeIsShownInWhateverFrameThatHappens) {
  // With such short ticks only the number of frames keeps the loop awake
  kEn::Application app(
      {.window_width = 320, .window_height = 240, .tick_rate = 1000.0, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_));

  std::atomic<int> frames_to_selection = 0;
  std::atomic<int> requested           = 0;
  std::atomic<int> shown               = 0;
  app.push_layer(std::make_unique<WidgetLayer>([&] {
    const bool select = frames_to_selection == 1;
    if (select) {
      requested = 1 - requested;
    }
    if (frames_to_selection > 0) {
      --frames_to_selection;
    }
    ImGui::BeginTabBar("Tabs");
    for (int i = 0; i < 2; ++i) {
      const bool selected = select && requested == i;
      if (ImGui::BeginTabItem(i == 0 ? "First" : "Second", nullptr,
                              selected ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None)) {
        shown = i;
        ImGui::EndTabItem();
      }
    }
    ImGui::EndTabBar();
  }));

  run_with(app, [&] {
    std::this_thread::sleep_for(1500ms);  // start up
    // A request keeps the loop running for three frames or a few more, so one of these is the last
    for (int frame = 1; frame <= 6; ++frame) {
      frames_to_selection = frame;
      app.request_redraw();
      std::this_thread::sleep_for(300ms);
      EXPECT_EQ(shown, requested) << "selected in frame " << frame;
      frames_to_selection = 0;
    }
  });
  EXPECT_EQ(requested, shown);
}

TEST_F(ApplicationLoop, TheTextCursorBlinksWithFewFrames) {
  kEn::Application app({.window_width = 320, .window_height = 240, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_));

  std::array<char, 16> text{};
  std::atomic<int> blinks = 0;
  int vertices            = 0;
  app.push_layer(std::make_unique<WidgetLayer>([&] {
    if (!ImGui::IsAnyItemActive()) {
      ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputText("##text", text.data(), text.size());
    // The cursor is the only thing that changes
    if (const int current = ImGui::GetWindowDrawList()->VtxBuffer.Size; current != vertices) {
      vertices = current;
      ++blinks;
    }
  }));

  int new_blinks = 0;
  int new_frames = 0;
  run_with(app, [&] {
    std::this_thread::sleep_for(1500ms);  // start up
    const int blinks_before = blinks;
    const int frames_before = counters_.frames;
    std::this_thread::sleep_for(2400ms);  // two periods
    new_blinks = blinks - blinks_before;
    new_frames = counters_.frames - frames_before;
  });
  EXPECT_GE(new_blinks, 3);
  EXPECT_LE(new_blinks, 5);
  EXPECT_LE(new_frames, 8);
}

TEST_F(ApplicationLoop, TooltipsAppearAfterTheMouseHasStopped) {
  kEn::Application app({.window_width = 320, .window_height = 240, .frame_mode = kEn::FrameMode::OnDemand});

  std::atomic<bool> move  = false;
  std::atomic<bool> shown = false;
  app.push_layer(std::make_unique<CountingLayer>(counters_, [&](kEn::Timestep /*delta*/) {
    if (!move.exchange(false)) {
      return;
    }
    // Calls the installed callbacks as GLFW does, since the real mouse cannot be moved
    GLFWwindow* window = app.main_window().native_window();
    const auto enter   = glfwSetCursorEnterCallback(window, nullptr);
    glfwSetCursorEnterCallback(window, enter);
    const auto position = glfwSetCursorPosCallback(window, nullptr);
    glfwSetCursorPosCallback(window, position);
    enter(window, GLFW_TRUE);
    position(window, 100.0, 100.0);
  }));
  app.push_layer(std::make_unique<WidgetLayer>([&] {
    ImGui::Button("Button", {300, 200});
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_Stationary)) {
      shown = true;
    }
  }));

  bool shown_in_time = false;
  run_with(app, [&] {
    std::this_thread::sleep_for(500ms);  // start up
    move = true;
    app.request_redraw();
    std::this_thread::sleep_for(1s);
    shown_in_time = shown;  // closing draws frames too
  });
  EXPECT_TRUE(shown_in_time);
}

/** @brief Has a worker that requests frames until the layer is destroyed. */
class WorkerLayer final : public kEn::Layer {
 public:
  explicit WorkerLayer(kEn::Application& app)
      : Layer("Worker"), worker_([&app](const std::stop_token& stop) {
          while (!stop.stop_requested()) {
            app.request_redraw();
            std::this_thread::sleep_for(1ms);
          }
        }) {}

 private:
  std::jthread worker_;
};

TEST_F(ApplicationLoop, WorkersMayRequestFramesUntilTheirLayerIsDestroyed) {
  kEn::Application app({.window_width = 320, .window_height = 240, .frame_mode = kEn::FrameMode::OnDemand});
  app.push_layer(std::make_unique<CountingLayer>(counters_));
  app.push_layer(std::make_unique<WorkerLayer>(app));

  run_with(app, [] { std::this_thread::sleep_for(500ms); });
  EXPECT_GE(counters_.ticks, 10);
}

}  // namespace
