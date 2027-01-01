#include "executable.hpp"

#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <cstddef>
#include <string>
#endif

namespace kEn {

namespace {

#ifdef _WIN32
std::filesystem::path executable_path() {
  std::wstring buffer(MAX_PATH, L'\0');
  while (true) {
    const std::size_t length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length < buffer.size()) {
      buffer.resize(length);
      return buffer;
    }
    buffer.resize(buffer.size() * 2);  // the path was cut off
  }
}
#else
std::filesystem::path executable_path() {
  std::error_code error;
  return std::filesystem::read_symlink("/proc/self/exe", error);
}
#endif

}  // namespace

std::filesystem::path executable_directory() {
  const std::filesystem::path path = executable_path();
  if (!path.empty()) {
    return path.parent_path();
  }

  std::error_code error;
  return std::filesystem::current_path(error);
}

}  // namespace kEn
