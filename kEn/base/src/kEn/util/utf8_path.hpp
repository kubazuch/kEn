#pragma once

#include <filesystem>
#include <string>
#include <string_view>

/** @file
 *  @ingroup ken
 */

namespace kEn::util {

/**
 * @brief Returns the path as UTF-8, with forward slashes.
 *
 * Unlike std::filesystem::path::string() it does not depend on the code page of Windows, which lacks most characters.
 * Use it for logs and for libraries that take UTF-8 file names.
 */
[[nodiscard]] inline std::string path_to_utf8(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return {reinterpret_cast<const char*>(text.data()), text.size()};
}

/** @brief Returns the path that a UTF-8 string names. */
[[nodiscard]] inline std::filesystem::path path_from_utf8(std::string_view text) {
  return {std::u8string(text.begin(), text.end())};  // a copy: char8_t must not alias char
}

}  // namespace kEn::util
