#pragma once

#include <string>
#include <vector>

#include <kEn/util/virtual_file_system.hpp>

/** @file
 *  @ingroup ken
 */

namespace kEn {

/** @brief GLSL with all includes resolved. */
struct PreprocessedGlsl {
  std::string source;
  /** @brief Names of the files, indexed by the source string number that the compiler prints in its messages. */
  std::vector<std::string> file_names;
};

/**
 * @brief Resolves `#include "file"` and `#pragma once`, inserting `#line` so that messages name the right place.
 *
 * An include is looked up next to the including file, then in Shader::kShaderDirectory; the extension @c .glsl may be
 * left out. A file that includes its own path gets the file that it overrides, which lets an application extend a
 * shader file of the engine. A `#version` in an included file is ignored.
 *
 * Problems are logged; a missing include is left out.
 *
 * @param files  Where includes are looked up.
 * @param root   The file to start from.
 */
[[nodiscard]] PreprocessedGlsl preprocess_glsl(const VirtualFileSystem& files, const VirtualFile& root);

}  // namespace kEn
