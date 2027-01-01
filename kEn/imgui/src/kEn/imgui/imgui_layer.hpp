#pragma once

#include <memory>
#include <optional>
#include <string>

#include <kEn/core/layer.hpp>
#include <kEn/core/timestep.hpp>
#include <kEn/event/event.hpp>

/** @file
 *  @ingroup ken
 */

namespace kEn {

class Device;
class ImguiBackend;
class Window;

/**
 * @brief Layer that owns the Dear ImGui backend lifecycle and handles input capture.
 *
 * Responsibilities:
 *   - on_attach(): initializes the ImGui context, style, DPI scaling, and the
 *     renderer backend (via ImguiBackend::create()).
 *   - on_detach(): shuts down the backend and destroys the ImGui context.
 *   - on_imgui(): override point for the ImguiLayer's own widgets (currently empty).
 *   - on_event(): intercepts mouse and keyboard events when ImGui wants to capture
 *     them (io.WantCaptureMouse / io.WantCaptureKeyboard), preventing them from
 *     reaching layers below.
 *
 * Frame rendering is NOT handled here. Use ImguiFrame (a separate RAII guard) to
 * bracket on_imgui() calls in the render loop.
 *
 * @note Creating multiple ImguiLayer instances is undefined behavior: the ImGui
 *       context is global and can only be initialized once per process.
 */
class ImguiLayer final : public Layer {
 public:
  /**
   * @brief Creates the layer; nothing is initialized until it is attached.
   * @param device  Device whose graphics API the backend draws with.
   * @param window  Window ImGui takes its input from. Both must outlive the attached layer.
   */
  ImguiLayer(Device& device, Window& window);
  ~ImguiLayer() override;

  /**
   * @brief Initializes the ImGui context and renderer backend.
   *
   * The window layout is kept in @c imgui.ini next to the executable. Set @c ImGui::GetIO().IniFilename afterwards to
   * keep it elsewhere, or to null not to keep it.
   */
  void on_attach() override;

  /** @brief Shuts down the renderer backend and destroys the ImGui context. */
  void on_detach() override;

  /** @brief Override point for ImguiLayer's own Dear ImGui widgets. Currently a no-op. */
  void on_imgui() override;

  /**
   * Dispatches the event to mouse/keyboard capture handlers.
   * @return true if ImGui wants to capture this event type, preventing propagation.
   */
  bool on_event(BaseEvent& event) override;

  /**
   * @brief Enable or disable event blocking.
   *
   * When enabled (the default) mouse/keyboard events are consumed whenever ImGui
   * wants to capture them, preventing them from reaching layers below. When
   * disabled, events always propagate down. This lets an application hand input
   * to an embedded viewport (e.g. while it is hovered) without ImGui swallowing
   * it, while keeping the rest of the ImGui UI interactive.
   */
  void set_block_events(bool block) { block_events_ = block; }

  /** @brief Returns whether event blocking is currently enabled. */
  [[nodiscard]] bool block_events() const { return block_events_; }

  /** @brief Returns the renderer backend. Only valid while the layer is attached. */
  [[nodiscard]] ImguiBackend& backend() const { return *backend_; }

  /**
   * @brief Returns how long the picture of the last ImGui frame stays valid if there is no input.
   *
   * Zero while a tab selected from code is being switched to, a tab bar scrolls or a modal background fades; the time
   * to the next blink of the text cursor while a text field is active; empty when nothing changes by itself. Effects
   * that follow input, such as delayed tooltips, are not included.
   *
   * @pre The layer is attached and no ImGui frame is open.
   */
  [[nodiscard]] std::optional<duration_t> time_to_next_change() const;

 private:
  /**
   * @brief Consumes mouse events when ImGui has focus.
   * @return io.WantCaptureMouse.
   */
  bool on_mouse_event(BaseEvent&);

  /**
   * @brief Consumes keyboard events when ImGui is actively accepting text input.
   * @return io.WantTextInput.
   */
  bool on_keyboard_event(BaseEvent&);

  Device* device_;
  Window* window_;
  std::unique_ptr<ImguiBackend> backend_;
  EventDispatcher dispatcher_;
  std::string ini_file_;  // ImGui keeps a pointer to it
  bool block_events_ = true;
};

}  // namespace kEn
