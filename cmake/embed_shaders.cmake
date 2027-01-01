include_guard(GLOBAL)

# embed_shaders(NAME <name> SHADER_DIR <dir> GENERATED_DIR <dir>)
#
# Generates embedded_shaders.hpp in GENERATED_DIR with the macro KEN_EMBEDDED_SHADERS, a list of {path, content} pairs of
# all shaders in SHADER_DIR; the paths look like "shaders/light.glsl". Sets EMBED_SHADERS_TARGET to the target to depend
# on.
function(embed_shaders)
  cmake_parse_arguments(ARG "" "NAME;SHADER_DIR;GENERATED_DIR" "" ${ARGN})

  # Re-run CMake when files are added or removed
  set(patterns "")
  foreach(extension IN ITEMS glsl vert frag geom tesc tese comp)
    list(APPEND patterns "${ARG_SHADER_DIR}/*.${extension}")
  endforeach()
  file(GLOB_RECURSE shaders CONFIGURE_DEPENDS ${patterns})

  # The list is passed in a file, so that removing a shader changes a dependency as well
  set(list_file "${ARG_GENERATED_DIR}/embedded_shaders.txt")
  string(REPLACE ";" "\n" list_content "${shaders}")
  file(CONFIGURE OUTPUT "${list_file}" CONTENT "${list_content}\n" @ONLY)

  set(header "${ARG_GENERATED_DIR}/embedded_shaders.hpp")
  set(script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/generate_embedded_shaders.cmake")
  add_custom_command(
    OUTPUT "${header}"
    COMMAND ${CMAKE_COMMAND} "-DLIST_FILE=${list_file}" "-DSHADER_DIR=${ARG_SHADER_DIR}" "-DOUTPUT_FILE=${header}"
            -P "${script}"
    DEPENDS ${shaders} "${list_file}" "${script}"
    COMMENT "Embedding shaders of ${ARG_NAME}"
    VERBATIM)
  add_custom_target(${ARG_NAME}__embed_shaders ALL DEPENDS "${header}")

  set(EMBED_SHADERS_TARGET ${ARG_NAME}__embed_shaders PARENT_SCOPE)
endfunction()
