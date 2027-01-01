#pragma once

#include <filesystem>

/** @file
 *  @ingroup ken
 */

namespace kEn {

/** @brief Returns the directory of the running executable, or the working directory if the system does not tell. */
[[nodiscard]] std::filesystem::path executable_directory();

}  // namespace kEn
