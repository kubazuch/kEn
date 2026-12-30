#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <kEn/core/core.hpp>
#include <kEn/core/layer_stack.hpp>
#include <kEn/core/scoped_instance.hpp>
#include <kEn/core/service_store.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/core/window.hpp>
#include <kEn/event/application_events.hpp>
#include <kEn/event/event.hpp>
#include <kEn/renderer/device.hpp>

/** @file
 *  @ingroup ken
 */

namespace kEn {

class ImguiLayer;

/** @brief When the Application draws frames. */
enum class FrameMode : std::uint8_t {
  Continuous, /**< Always, as fast as possible or once per vertical blank with VSync. */
  OnDemand    /**< Only after an event or Application::request_redraw(); the main loop sleeps in between. */
};

/** @brief Configuration parameters for the Application.
 *
 *  Passed to the Application constructor to configure the main window.
 *  All fields have sensible defaults; only override what differs.
 */
struct ApplicationSpec {
  std::string title           = "kEngine";           /**< Window title bar text. */
  std::uint32_t window_width  = 1280;                /**< Initial window width in pixels. */
  std::uint32_t window_height = 720;                 /**< Initial window height in pixels. */
  Device::Api api             = Device::Api::OpenGL; /**< Graphics API to use. */
  bool enable_debug           = false; /**< Enable GPU debug output and push the internal DebugLayer overlay. */
  double tick_rate            = 60.0;  /**< Updates per second; must be positive. */
  FrameMode frame_mode        = FrameMode::Continuous; /**< When frames are drawn. */
};

/** @brief Core singleton that owns the main loop, window, and layer stack.
 *
 *  @details
 *  Application implements a fixed-timestep game loop decoupled from rendering:
 *  - **Update** runs at the fixed rate ApplicationSpec::tick_rate.  Each tick advances
 *    every layer via Layer::on_update() with a constant @ref Timestep.
 *  - **Render** runs as often as the @ref FrameMode says.  The `alpha` parameter passed to
 *    Layer::on_render() is the fractional tick interpolation factor
 *    `lag / tick_time()`, allowing smooth sub-tick interpolation.
 *  - **ImGui** passes are issued once per frame after all render passes.
 *
 *  With FrameMode::OnDemand the loop stops, updates included, while nothing happens, and time spent asleep is not
 *  simulated.  Every @ref request_redraw() keeps it running for at least three more frames and two more ticks.  Every
 *  event keeps it running for at least a second, for what ImGui shows some time after the input, e.g. tooltips, and it
 *  does not stop while a key or a mouse button is held.  Single frames are drawn for the blinking text cursor of ImGui
 *  and, with ApplicationSpec::enable_debug, every second to keep the counters of the debug overlay current.
 *
 *  Only one Application may exist at a time (asserted in the constructor).
 *  The global instance is accessible via @ref instance().
 *
 *  Layers are processed front-to-back for updates/renders and back-to-front
 *  for event delivery.  Overlays (pushed via @ref push_overlay()) always sit
 *  on top of regular layers in the stack.
 *
 *  @note Either include entry_point.hpp and implement @ref create_application(), or create the application in your own
 *        @c main() and call @ref run().
 */
class Application {
 public:
  /** @brief Constructs the application, creates the window, and initialises the renderer.
   *
   *  Automatically pushes an ImguiLayer overlay (and a DebugLayer when `spec.enable_debug` is set).
   *  Asserts that no other Application instance exists.
   *
   *  @param spec  Window and title configuration.  Defaults to @ref ApplicationSpec{}.
   */
  explicit Application(ApplicationSpec spec = {});

  virtual ~Application();

  /** @brief Runs the main loop until the window is closed.
   *
   *  Processes window events, drives fixed-rate updates, and renders each frame.
   *  Updates @ref fps() and @ref tps() counters once per second.
   *  Returns only after @ref running_ is set to false (e.g., on WindowCloseEvent).
   */
  void run();

  /** @brief Makes the loop draw again in FrameMode::OnDemand; has no effect in FrameMode::Continuous.
   *
   *  May be called from any thread while the application exists, e.g. by a worker that has a result to show. An
   *  animation calls it in each Layer::on_update() for as long as it plays.
   */
  void request_redraw();

  /** @brief Changes when frames are drawn. */
  void set_frame_mode(FrameMode mode) { spec_.frame_mode = mode; }

  /** @brief Returns when frames are drawn. */
  [[nodiscard]] FrameMode frame_mode() const { return spec_.frame_mode; }

  /** @brief Returns the duration of one update, the inverse of ApplicationSpec::tick_rate. */
  [[nodiscard]] duration_t tick_time() const { return tick_time_; }

  /** @brief Pushes a layer onto the layer stack below all overlays.
   *  @param layer  Ownership is transferred to the stack; on_attach() is called immediately.
   */
  void push_layer(std::unique_ptr<Layer> layer);

  /** @brief Pushes an overlay on top of all regular layers in the stack.
   *  @param overlay  Ownership is transferred to the stack; on_attach() is called immediately.
   */
  void push_overlay(std::unique_ptr<Layer> overlay);

  /** @brief Returns a reference to the application's main window. */
  Window& main_window() const { return *window_; }

  /** @brief Returns a reference to the GPU device (command dispatch + resource creation). */
  Device& device() const { return *device_; }

  /** @brief Returns the internal ImGui overlay layer (input capture + backend lifecycle). */
  ImguiLayer& imgui_layer() const { return *imgui_layer_; }

  /** @brief Returns objects that live as long as the application; they are destroyed after the layers and before the
   *         device.
   */
  [[nodiscard]] ServiceStore& services() { return services_; }

  /** @brief Returns the global Application singleton.
   *  @pre An Application exists; asserted. Valid until its last member is destroyed, so layers may use it in
   *       Layer::on_detach() and in their destructors.
   */
  static Application& instance() { return ScopedInstance<Application>::get(); }

  /** @brief Frames drawn per second, updated once per second. In FrameMode::OnDemand it covers the time asleep too,
   *         and is not updated during it unless ApplicationSpec::enable_debug is set.
   */
  [[nodiscard]] uint16_t fps() const { return fps_; }

  /** @brief Ticks per second; see @ref fps(). */
  [[nodiscard]] uint16_t tps() const { return tps_; }

  DELETE_COPY_MOVE(Application);

  /** @brief Tick duration at the default tick rate. */
  KEN_DEPRECATED("use tick_time()") static constexpr duration_t kTickTime = std::chrono::microseconds(16667);

 private:
  /** @brief Keeps the loop running for the frames and ticks that every wake-up guarantees. */
  void stay_awake();

  /** @brief Keeps the loop running until ImGui has finished reacting to an event. */
  void stay_awake_after_event();

  /** @brief Returns true while the loop must not sleep. */
  [[nodiscard]] bool is_awake() const;

  /** @brief Processes window events, sleeping first when nothing needs a frame. Returns true if it slept.
   *  @param counters_due  When fps() and tps() are updated next; the debug overlay ends the sleep then.
   */
  bool process_events(std::chrono::steady_clock::time_point counters_due);

  /** @brief Plans the next frame that ImGui needs without an event. */
  void schedule_imgui_frame();

  /** @brief Advances all layers by one fixed tick. */
  void update();

  /** @brief Renders all layers with the given interpolation factor.
   *  @param alpha  Fractional position within the current tick in [0, 1).
   */
  void render(double alpha);

  bool on_window_close(WindowCloseEvent& e);
  bool on_window_resize(WindowResizeEvent& e);

  /** @brief Dispatches a window event to the Application's own handlers first,
   *         then propagates it down the layer stack in reverse order until handled.
   */
  void window_event_handler(BaseEvent& e);

  // Destroyed bottom to top: the layers first, then everything they use, and GPU resources before the device
  ScopedInstance<Application> scoped_instance_{*this};
  ApplicationSpec spec_;
  duration_t tick_time_;
  std::unique_ptr<Window> window_;
  ScopedInstance<Window> input_window_{*window_};  // what kEn::input reads
  std::unique_ptr<Device> device_;
  ServiceStore services_;
  ImguiLayer* imgui_layer_ = nullptr;
  EventDispatcher dispatcher_;
  bool running_   = true;
  bool minimized_ = false;
  duration_t time_{};
  std::atomic<bool> redraw_requested_ = false;
  int awake_frames_                   = 0;  // frames and ticks left before the loop may sleep
  int awake_ticks_                    = 0;
  std::chrono::steady_clock::time_point awake_until_;
  std::chrono::steady_clock::time_point imgui_due_ = std::chrono::steady_clock::time_point::max();
  uint16_t fps_ = 0, tps_ = 0;

  // Last: layers may use all of the above until they are destroyed, also from their threads
  LayerStack layer_stack_;
};

/** @brief Returns the GPU device of the current application.
 *
 *  Shorthand for @c Application::instance().device(). Code meant to work without an Application takes a @ref Device
 *  instead.
 */
inline Device& device() { return Application::instance().device(); }

/** @brief Factory function that the client application must define.
 *
 *  Called from main() (defined in entry_point.hpp) to create the concrete
 *  Application subclass, which main() runs and destroys.
 *
 *  @param args  Command-line arguments forwarded from @c main().
 *  @return      The application, e.g. `std::make_unique<MyApp>()`.
 */
std::unique_ptr<Application> create_application(std::vector<std::string_view> args);
}  // namespace kEn
