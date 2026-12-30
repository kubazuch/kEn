#include "imgui_backend.hpp"

#include <memory>

#include <kEn/core/assert.hpp>
#include <kEn/core/log.hpp>
#include <kEn/renderer/device.hpp>

#include <platform/opengl/opengl_imgui_backend.hpp>

namespace kEn {

std::unique_ptr<ImguiBackend> ImguiBackend::create(const Device& device) {
  switch (device.api()) {
    case Device::Api::OpenGL:
      return std::make_unique<OpenglImguiBackend>();
    case Device::Api::D3D11:
      KEN_CORE_CRITICAL("Only OpenGL is currently supported");
      KEN_UNREACHABLE();
  }
  KEN_UNREACHABLE();
}

}  // namespace kEn
