# Script of embed_shaders(): writes OUTPUT_FILE from the shaders named in LIST_FILE, one per line.
foreach(variable IN ITEMS LIST_FILE SHADER_DIR OUTPUT_FILE)
  if(NOT DEFINED ${variable})
    message(FATAL_ERROR "${variable} must be defined")
  endif()
endforeach()

file(STRINGS "${LIST_FILE}" shaders)
set(literals "")
set(entries "")
foreach(shader IN LISTS shaders)
  file(RELATIVE_PATH path "${SHADER_DIR}" "${shader}")
  string(MAKE_C_IDENTIFIER "${path}" name)
  file(READ "${shader}" content)
  # The content starts right after the parenthesis: line numbers have to match those of the file
  string(APPEND literals "inline constexpr std::string_view ${name} = R\"KEN_GLSL(${content})KEN_GLSL\";\n\n")
  string(APPEND entries " \\\n  {\"shaders/${path}\", ::kEn::embedded_shaders::${name}},")
endforeach()

file(WRITE "${OUTPUT_FILE}" "#pragma once

#include <string_view>

namespace kEn::embedded_shaders {

${literals}}  // namespace kEn::embedded_shaders

#define KEN_EMBEDDED_SHADERS${entries}
")
