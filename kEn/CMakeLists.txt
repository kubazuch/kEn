project(kEn CXX C)

cmake_minimum_required(VERSION 3.20)
include(../cmake/dependencies.cmake)
include(../cmake/configure_library.cmake)

option(BUILD_TESTS "Fetch GoogleTest and build tests" OFF)
option(USE_SYSTEM_INCLUDE "Marks includes as system" ON)
option(KEN_REQUIRE_GL_TESTS "Fail the GPU tests instead of skipping them when no OpenGL 4.5 context is available" OFF)

fetch_glfw()
fetch_spdlog()
fetch_imgui()
fetch_imguizmo()
fetch_implot()
fetch_glad()
fetch_assimp()
fetch_stb()
fetch_nfd()
if(TRACY_ENABLE)
  fetch_tracy()
endif()

# ##############################################################################
# Vendor: mikktspace (C library)
# ##############################################################################
add_library(mikktspace STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/mikktspace.c"
)
target_include_directories(mikktspace PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor"
)

if(WIN32)
    list(APPEND KEN_COMPILE_DEFS KEN_PLATFORM_WIN)
endif()

configure_library(
    NAME kEn
    DEPS_PUBLIC mEn glfw spdlog imgui imguizmo implot glad assimp stb nfd mikktspace
    COMPILE_DEFINITIONS
        GLFW_INCLUDE_NONE
        STB_IMAGE_IMPLEMENTATION
        ${KEN_COMPILE_DEFS}
        $<$<CONFIG:Debug>:KEN_DEBUG_BUILD>
)

if(TARGET kEn_tests)
  target_compile_definitions(kEn_tests PRIVATE KEN_REQUIRE_GL=$<BOOL:${KEN_REQUIRE_GL_TESTS}>)

  # An application with its own main(): neither entry_point.hpp nor create_application()
  add_executable(kEn_own_main_test tests_own_main/main.cpp)
  target_link_libraries(kEn_own_main_test PRIVATE kEn)
  target_compile_definitions(kEn_own_main_test PRIVATE KEN_REQUIRE_GL=$<BOOL:${KEN_REQUIRE_GL_TESTS}>)
  add_test(NAME kEn.OwnMain COMMAND kEn_own_main_test)
  set_tests_properties(kEn.OwnMain PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

# ##############################################################################
# Shader embedding
# ##############################################################################
# Set shader source directory and generated output directory.
set(SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders")
set(GENERATED_SHADERS_DIR "${CMAKE_BINARY_DIR}/generated")

# Include the reusable shader-embedding module (assumed to be in the same directory)
include(../cmake/embed_shaders.cmake)
embed_shaders(
    NAME kEn
    SHADER_DIR "${SHADER_DIR}"
    GENERATED_DIR "${GENERATED_SHADERS_DIR}"
)
add_dependencies(kEn ${EMBED_SHADERS_TARGET})

# Convenience target for CI: generates all headers needed for clang-tidy
# without compiling any kEn/mEn/Sandbox C++ sources.
add_custom_target(generate_all DEPENDS ${EMBED_SHADERS_TARGET} glad)
