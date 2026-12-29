# Everything an app repository needs to build on kEn. Its root CMakeLists.txt:
#
#   cmake_minimum_required(VERSION 3.30)
#   include(kEn/cmake/ken_app.cmake)
#   find_repo_version(VERSION IS_STABLE)
#   project(myapp LANGUAGES CXX C VERSION ${VERSION})
#   ken_setup_project()
#   add_subdirectory(kEn)
#   add_subdirectory(app)   # holds a CMakeLists.txt with ken_add_app(app)
include_guard(GLOBAL)

find_package(Git)
include(${CMAKE_CURRENT_LIST_DIR}/find_repo_version.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/generate_clangd_file.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/configure_binary.cmake)

# ken_setup_project()
#
# Settings of a top-level project: C++23, bin/ and lib/ output directories, CTest, the .clangd file (option
# GENERATE_CLANGD_FILE) and the generated version.hpp. Call it after project() and before add_subdirectory(kEn).
# A macro, because the variables have to reach the caller's scope.
macro(ken_setup_project)
  set(CMAKE_CXX_STANDARD 23)
  set(CMAKE_CXX_SCAN_FOR_MODULES OFF)  # no C++20 named modules

  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

  include(CTest)

  option(GENERATE_CLANGD_FILE "Generate the .clangd file for the host operating system" ON)
  if(GENERATE_CLANGD_FILE)
    generate_clangd_file("${PROJ_CXX_FLAGS}")
  endif()

  ken_generate_version_header()
endmacro()

# ken_generate_version_header()
#
# Writes version.hpp (namespace version) to <build>/generated, which is on the include path of every ken_add_app and
# ken_add_library target. Needs find_repo_version(VERSION IS_STABLE); a build with uncommitted changes is never stable.
function(ken_generate_version_header)
  set(APP_GIT_DESCRIBE "")
  if(GIT_EXECUTABLE)
    execute_process(
      COMMAND ${GIT_EXECUTABLE} describe --always --dirty
      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
      OUTPUT_VARIABLE APP_GIT_DESCRIBE
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET)
  endif()

  set(APP_IS_STABLE false)
  if(IS_STABLE AND NOT APP_GIT_DESCRIBE MATCHES "-dirty$")
    set(APP_IS_STABLE true)
  endif()

  message(STATUS "Version: ${CMAKE_PROJECT_VERSION} (${APP_GIT_DESCRIBE})")
  configure_file(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/app_version.hpp.in "${CMAKE_BINARY_DIR}/generated/version.hpp" @ONLY)
endfunction()

# ken_add_app(<name> [DEPS <targets...>] [SHARED_ASSETS <dirs...>] [OUTPUT_DIR <dir>])
#
# Adds the executable <name> from src/**/*.cpp, linked to kEn::kEn and DEPS. It is built into OUTPUT_DIR (default
# bin/<name>/, so assets and imgui.ini of different apps never clash). Copied next to it: the content of every
# SHARED_ASSETS directory, then the app's own assets/ (later files win on a name clash), and imgui.ini whenever it
# changes. tests/ is added when BUILD_TESTING is on and it has a CMakeLists.txt.
function(ken_add_app NAME)
  cmake_parse_arguments(ARG "" "OUTPUT_DIR" "DEPS;SHARED_ASSETS" ${ARGN})
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "ken_add_app(${NAME}): unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_OUTPUT_DIR)
    set(ARG_OUTPUT_DIR ${CMAKE_BINARY_DIR}/bin/${NAME})
  endif()

  configure_binary(NAME ${NAME} DEPS_PUBLIC kEn::kEn ${ARG_DEPS})
  set_target_properties(${NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${ARG_OUTPUT_DIR})

  # One target per directory, chained so that they are copied in order and the app's own assets come last
  set(previous "")
  set(index 0)
  foreach(dir IN LISTS ARG_SHARED_ASSETS)
    get_filename_component(dir "${dir}" ABSOLUTE)
    if(NOT IS_DIRECTORY "${dir}")
      message(FATAL_ERROR "ken_add_app(${NAME}): no such SHARED_ASSETS directory: ${dir}")
    endif()
    set(copy ${NAME}__copy_shared_assets_${index})
    add_custom_target(${copy}
      COMMENT "Copying shared assets for ${NAME}"
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${dir}" "$<TARGET_FILE_DIR:${NAME}>/assets")
    if(previous)
      add_dependencies(${copy} ${previous})
    endif()
    set(previous ${copy})
    math(EXPR index "${index} + 1")
  endforeach()
  if(previous)
    add_dependencies(${NAME} ${previous})
    if(TARGET ${NAME}__copy_assets)
      add_dependencies(${NAME}__copy_assets ${previous})
    endif()
  endif()

  set(imgui_ini "${CMAKE_CURRENT_SOURCE_DIR}/imgui.ini")
  if(EXISTS "${imgui_ini}")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/imgui.ini.stamp")
    add_custom_command(
      OUTPUT ${stamp}
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${NAME}>"
      COMMAND ${CMAKE_COMMAND} -E copy "${imgui_ini}" "$<TARGET_FILE_DIR:${NAME}>/imgui.ini"
      COMMAND ${CMAKE_COMMAND} -E touch ${stamp}
      DEPENDS "${imgui_ini}"
      COMMENT "Copying imgui.ini to output directory")
    add_custom_target(${NAME}__copy_imgui_ini DEPENDS ${stamp})
    add_dependencies(${NAME} ${NAME}__copy_imgui_ini)
  endif()

  if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
  endif()
endfunction()

# ken_add_library(<name> [ALIAS <alias>] [DEPS <targets...>])
#
# Adds the static library <name> from src/**/*.cpp for code shared by several apps, linked publicly to kEn::kEn and
# DEPS, with src/ on the include path. tests/ is added as in ken_add_app.
function(ken_add_library NAME)
  cmake_parse_arguments(ARG "" "ALIAS" "DEPS" ${ARGN})
  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "ken_add_library(${NAME}): unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()

  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
  add_library(${NAME} STATIC ${sources})
  if(ARG_ALIAS)
    add_library(${ARG_ALIAS} ALIAS ${NAME})
  endif()
  target_link_libraries(${NAME} PUBLIC kEn::kEn ${ARG_DEPS})
  target_include_directories(${NAME} PUBLIC src "${CMAKE_BINARY_DIR}/generated")
  target_compile_options(${NAME} PRIVATE ${PROJ_CXX_FLAGS})

  if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
  endif()
endfunction()
