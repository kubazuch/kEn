#include "device.hpp"

#include <span>

#include <kEn/util/virtual_file_system.hpp>

namespace kEn {

Device::Device(std::span<const EmbeddedFile> engine_files) {
  files_.mount(engine_files);
  files_.mount_application_assets();
}

}  // namespace kEn
