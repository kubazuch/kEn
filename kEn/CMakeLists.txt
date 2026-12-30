project(kEn CXX C)

cmake_minimum_required(VERSION 3.20)
include(../cmake/dependencies.cmake)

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
add_library(mikktspace STATIC vendor/mikktspace.c)
target_include_directories(mikktspace PUBLIC vendor)

# ##############################################################################
# Shader embedding
# ##############################################################################
include(../cmake/embed_shaders.cmake)
set(GENERATED_SHADERS_DIR "${CMAKE_BINARY_DIR}/generated")
embed_shaders(
    NAME kEn
    SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/gfx/assets/shaders"
    GENERATED_DIR "${GENERATED_SHADERS_DIR}"
)

# Convenience target for CI: generates all headers needed for clang-tidy
# without compiling any kEn/mEn/Sandbox C++ sources.
add_custom_target(generate_all DEPENDS ${EMBED_SHADERS_TARGET} glad)

# ##############################################################################
# Modules
# ##############################################################################
# ken_add_module(<name> PUBLIC <targets...> [PRIVATE <targets...>])
#
# Adds the static library kEn_<name>, alias kEn::<name>, from <name>/src. That directory is the only one of kEn's on its
# include path besides those of the modules it links, so including a header of any other module does not compile. PUBLIC
# lists what the module's headers include, PRIVATE what only its sources do.
function(ken_add_module NAME)
  cmake_parse_arguments(ARG "" "" "PUBLIC;PRIVATE" ${ARGN})
  set(target kEn_${NAME})

  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${NAME}/src/*.cpp")
  add_library(${target} STATIC ${sources})
  add_library(kEn::${NAME} ALIAS ${target})

  set(system "")
  if(USE_SYSTEM_INCLUDE)
    set(system SYSTEM)
  endif()
  target_include_directories(${target} ${system} PUBLIC ${NAME}/src)
  target_link_libraries(${target} PUBLIC ${ARG_PUBLIC} PRIVATE ${ARG_PRIVATE})
  target_compile_features(${target} PUBLIC cxx_std_23)
  target_compile_options(${target} PRIVATE ${PROJ_CXX_FLAGS})
endfunction()

# In dependency order: a module may link only those above it
ken_add_module(base PUBLIC mEn spdlog)
target_compile_definitions(kEn_base PUBLIC
  $<$<PLATFORM_ID:Windows>:KEN_PLATFORM_WIN>
  $<$<CONFIG:Debug>:KEN_DEBUG_BUILD>)
if(TRACY_ENABLE)
  target_link_libraries(kEn_base PUBLIC TracyClient)
endif()

ken_add_module(platform PUBLIC kEn::base glfw)
target_compile_definitions(kEn_platform PUBLIC GLFW_INCLUDE_NONE)

ken_add_module(dialogs PUBLIC kEn::base PRIVATE nfd)

ken_add_module(gfx PUBLIC kEn::base imgui PRIVATE kEn::platform glad stb)
target_include_directories(kEn_gfx PRIVATE "${GENERATED_SHADERS_DIR}")
target_compile_definitions(kEn_gfx PRIVATE STB_IMAGE_IMPLEMENTATION)
add_dependencies(kEn_gfx ${EMBED_SHADERS_TARGET})

ken_add_module(imgui PUBLIC kEn::base PRIVATE kEn::platform kEn::gfx imgui imguizmo implot)

ken_add_module(app PUBLIC kEn::platform kEn::gfx kEn::imgui)

ken_add_module(scene PUBLIC kEn::gfx PRIVATE kEn::platform)

ken_add_module(render PUBLIC kEn::scene PRIVATE kEn::app)

ken_add_module(assets PUBLIC kEn::render PRIVATE kEn::app assimp mikktspace)

# Everything, together with the third-party libraries that applications use directly
add_library(kEn INTERFACE)
target_include_directories(kEn SYSTEM INTERFACE umbrella/src)
target_link_libraries(kEn INTERFACE
  kEn::base kEn::platform kEn::dialogs kEn::gfx kEn::imgui kEn::app kEn::scene kEn::render kEn::assets
  glad imguizmo implot stb)

# ##############################################################################
# Tests
# ##############################################################################
if(BUILD_TESTS)
  include(CTest)
  enable_testing()
  include(GoogleTest)

  file(GLOB tests_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
  add_executable(kEn_tests ${tests_sources})
  target_link_libraries(kEn_tests PRIVATE GTest::gtest_main kEn)
  target_compile_definitions(kEn_tests PRIVATE KEN_REQUIRE_GL=$<BOOL:${KEN_REQUIRE_GL_TESTS}>)
  # Shaders are loaded from tests/assets
  gtest_discover_tests(kEn_tests TEST_PREFIX "kEn." WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests")

  # An application with its own main(): neither entry_point.hpp nor create_application()
  add_executable(kEn_own_main_test tests_own_main/main.cpp)
  target_link_libraries(kEn_own_main_test PRIVATE kEn)

  # Only the GPU layer: no application, no model loading, no file dialogs
  add_executable(kEn_gfx_only_test tests_gfx_only/main.cpp)
  target_link_libraries(kEn_gfx_only_test PRIVATE kEn::gfx)
  include(../cmake/assert_not_linked.cmake)
  ken_assert_not_linked(kEn_gfx_only_test assimp nfd mikktspace kEn_app kEn_imgui)

  foreach(test IN ITEMS own_main gfx_only)
    target_compile_definitions(kEn_${test}_test PRIVATE KEN_REQUIRE_GL=$<BOOL:${KEN_REQUIRE_GL_TESTS}>)
  endforeach()
  add_test(NAME kEn.OwnMain COMMAND kEn_own_main_test)
  add_test(NAME kEn.GfxOnly COMMAND kEn_gfx_only_test)
  set_tests_properties(kEn.OwnMain kEn.GfxOnly PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()
