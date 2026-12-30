#include <gtest/gtest.h>
#include <imgui/imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <stop_token>
#include <thread>
#include <utility>

#include <kEn/core/application.hpp>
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
  }

  void on_render(double /*alpha*/) override {
    ++counters_->frames;
    if (counters_->close) {
      kEn::Application::instance().main_window().close();
    }
  }

 private:
  Counters* counters_;
  std::function<void(kEn::Timestep)> on_tick_;
};

class ApplicationLoop : public ::testing::Test {
 protected:
  void SetUp() override {
    if (kEn::Device::create_headless(kEn::Device::Api::OpenGL) != nullptr) {
      return;
    }
    if (KEN_REQUIRE_GL != 0) {
      FAIL() << "no OpenGL 4.5 context (built with KEN_REQUIRE_GL_TESTS)";
    }
    GTEST_SKIP() << "no OpenGL 4.5 context";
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
    // On a desktop the mouse or a focus change may rightly wake the window, so wait for it to be left alone
    for (int attempt = 0; attempt < 10; ++attempt) {
      std::this_thread::sleep_for(500ms);
      const int before = counters_.frames;
      std::this_thread::sleep_for(3s);
      idle_frames = counters_.frames - before;
      if (idle_frames <= 4) {
        break;
      }
    }
  });
  EXPECT_GE(idle_frames, 2);
  EXPECT_LE(idle_frames, 4);
  EXPECT_LE(app.fps(), 5);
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
