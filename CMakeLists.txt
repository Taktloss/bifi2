cmake_minimum_required(VERSION 3.24)
project(bifi2 VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BIFI_BUILD_TESTS "Build unit tests" ON)
option(BIFI_BUILD_GAME "Build the game executable (needs SDL3)" ON)
option(BIFI_FETCH_SDL "Download and build SDL3 if no installed SDL3 is found" ON)
option(BIFI_WERROR "Treat compiler warnings as errors (own code)" OFF)
set(BIFI_SANITIZE "" CACHE STRING "Sanitizers for GCC/Clang, e.g. address,undefined")

if(BIFI_SANITIZE AND NOT MSVC)
  # Whole build (including SDL/Nuked OPL3), so that the instrumentation is consistent.
  add_compile_options(-fsanitize=${BIFI_SANITIZE} -fno-omit-frame-pointer -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${BIFI_SANITIZE})
endif()

function(bifi_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
    if(BIFI_WERROR)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(BIFI_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# Data layer: reading the user's original files (no game data is part of this project).
add_library(bifi_data STATIC
  src/data/crc32.cpp
  src/data/implode.cpp
  src/data/pak.cpp
  src/data/dosexe.cpp
  src/data/manifest.cpp
  src/data/rib.cpp
)
# Nuked OPL3 (LGPL-2.1-or-later, unchanged, third_party/nuked-opl3/VERSION.txt)
add_library(nuked_opl3 STATIC third_party/nuked-opl3/opl3.c)
target_include_directories(nuked_opl3 PUBLIC third_party/nuked-opl3)

add_library(bifi_core STATIC
  src/core/dosmem.cpp
  src/core/heap.cpp
  src/core/dosmcb.cpp
  src/core/vfs.cpp
  src/core/dos.cpp
  src/core/vtime.cpp
  src/core/rng.cpp
  src/core/machine.cpp
  src/core/opl.cpp
  src/core/pcm.cpp
  src/core/pchw.cpp
)
target_include_directories(bifi_core PUBLIC src)
target_link_libraries(bifi_core PUBLIC bifi_data nuked_opl3)
bifi_warnings(bifi_core)

add_library(bifi_engine STATIC
  src/engine/xp01.cpp
  src/engine/xp00.cpp
  src/engine/program.cpp
  src/engine/framereplay.cpp
  src/engine/xp00_m1076.cpp
  src/engine/xp00_m1311.cpp
  src/engine/m10d7.cpp
  src/engine/m306f.cpp
  src/engine/dosfiles.cpp
  src/engine/m300f.cpp
  src/engine/m3044.cpp
  src/engine/m1104.cpp
  src/engine/m1000.cpp
  src/engine/m1e5c.cpp
  src/engine/m2ea0.cpp
  src/engine/m1e40.cpp
  src/engine/m1060.cpp
  src/engine/m1ec8.cpp
  src/engine/m12d5.cpp
  src/engine/m2c3c.cpp
  src/engine/m27c7.cpp
  src/engine/m16e3.cpp
  src/engine/m2b72.cpp
  src/engine/m12af.cpp
  src/engine/m1de4.cpp
  src/engine/m1b7e.cpp
  src/engine/m2819.cpp
  src/engine/m173c.cpp
  src/engine/m1751.cpp
  src/engine/m1284.cpp
  src/engine/m13f7.cpp
  src/engine/m1f48.cpp
  src/engine/m15dc.cpp
  src/engine/m3110.cpp
  src/engine/m1e17.cpp
  src/engine/m1d22.cpp
  src/engine/m180c.cpp
  src/engine/m19b6.cpp
  src/engine/m1fe3.cpp
  src/engine/m20bc.cpp
  src/engine/m2117.cpp
  src/engine/m24de.cpp
  src/engine/m2407.cpp
  src/engine/m245b.cpp
  src/engine/m2485.cpp
  src/engine/m2523.cpp
  src/engine/m254f.cpp
  src/engine/m25a5.cpp
  src/engine/m25eb.cpp
  src/engine/m207a.cpp
  src/engine/m209a.cpp
  src/engine/m2187.cpp
  src/engine/m21b0.cpp
  src/engine/m2258.cpp
  src/engine/m22c1.cpp
  src/engine/m2340.cpp
  src/engine/m2379.cpp
  src/engine/m23cd.cpp
  src/engine/m256b.cpp
  src/engine/m2624.cpp
  src/engine/m2746.cpp
  src/engine/m2776.cpp
  src/engine/m1d84.cpp
  src/engine/m1ee6.cpp
  src/engine/m1c5e.cpp
  src/engine/m267b.cpp
  src/engine/m26a0.cpp
  src/engine/m26d7.cpp
  src/engine/m26eb.cpp
  src/engine/m24f9.cpp
  src/engine/m2715.cpp
  src/engine/m2975.cpp
  src/engine/psm_mus.cpp
  src/engine/psm_dma.cpp
  src/engine/runner.cpp
)
target_include_directories(bifi_engine PUBLIC src)
target_link_libraries(bifi_engine PUBLIC bifi_core bifi_gfx nuked_opl3)
bifi_warnings(bifi_engine)

add_library(bifi_gfx STATIC
  src/gfx/palette.cpp
  src/gfx/sprite.cpp
  src/gfx/dirty.cpp
  src/gfx/surface.cpp
)
target_include_directories(bifi_gfx PUBLIC src)
bifi_warnings(bifi_gfx)
target_include_directories(bifi_data PUBLIC src)
bifi_warnings(bifi_data)

if(BIFI_BUILD_TESTS)
  enable_testing()
  add_executable(bifi_tests
    tests/test_main.cpp
    tests/test_data.cpp
    tests/test_core.cpp
    tests/test_pchw.cpp
  )
  target_link_libraries(bifi_tests PRIVATE bifi_data bifi_core)
  bifi_warnings(bifi_tests)
  add_test(NAME bifi_tests COMMAND bifi_tests)
  # Probe for the differential tests against the emulated original (tests/re/*.py).
  add_executable(bifi_probe tests/probe.cpp)
  target_link_libraries(bifi_probe PRIVATE bifi_data bifi_gfx bifi_core bifi_engine)
  bifi_warnings(bifi_probe)
endif()

if(BIFI_BUILD_GAME)
  find_package(SDL3 CONFIG QUIET)
  if(NOT SDL3_FOUND)
    if(NOT BIFI_FETCH_SDL)
      message(FATAL_ERROR "SDL3 not found (set SDL3_DIR or enable BIFI_FETCH_SDL)")
    endif()
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
      GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
      GIT_TAG release-3.4.16
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL3)
  endif()

  # Dear ImGui (MIT, unchanged, third_party/imgui/VERSION.txt): setup screen
  add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl3.cpp
    third_party/imgui/backends/imgui_impl_sdlrenderer3.cpp
  )
  target_include_directories(imgui SYSTEM PUBLIC third_party/imgui third_party/imgui/backends)
  target_link_libraries(imgui PUBLIC SDL3::SDL3)
  add_library(bifi_platform STATIC
    src/platform/config.cpp
    src/platform/datapath.cpp
    src/platform/display.cpp
    src/platform/folder_list.cpp
    src/platform/frontend.cpp
    src/platform/input_map.cpp
    src/platform/menu.cpp
    src/platform/menu_look.cpp
    src/platform/setup_ui.cpp
    src/platform/upscale.cpp
  )
  target_include_directories(bifi_platform PUBLIC src)
  target_link_libraries(bifi_platform PUBLIC bifi_data bifi_core imgui SDL3::SDL3)
  bifi_warnings(bifi_platform)

  add_executable(bifi2
    src/main.cpp
    src/viewer/room_view.cpp
  )
  target_link_libraries(bifi2 PRIVATE bifi_platform bifi_engine bifi_data bifi_gfx bifi_core imgui SDL3::SDL3)
  # Windows: GUI program (no console window); SDL_main provides WinMain and UTF-8 argv.
  set_target_properties(bifi2 PROPERTIES WIN32_EXECUTABLE TRUE)
  bifi_warnings(bifi2)

  if(BIFI_BUILD_TESTS)
    # Menu operated with injected events (no real window or sound); own user folder.
    add_executable(bifi_menu_test tests/test_menu.cpp)
    target_link_libraries(bifi_menu_test PRIVATE bifi_platform)
    bifi_warnings(bifi_menu_test)
    foreach(part bedienung maus)
      add_test(NAME bifi_menu_${part} COMMAND bifi_menu_test "${CMAKE_BINARY_DIR}/menu-test-${part}" ${part})
    endforeach()
  endif()
endif()
