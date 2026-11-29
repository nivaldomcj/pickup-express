cmake_minimum_required(VERSION 3.24)
project(pickup_express LANGUAGES CXX)

# Port of PickUp Express (docs/re-feasibility.md, docs/stack-research.md).
# Game data is never bundled: every program takes the path of the player's
# own extracted disc.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

# Asset formats (.gti images, .ccf scenes, .fnt fonts): docs/formats/
add_library(pux_formats STATIC
  src/formats/gti.cpp
  src/formats/ccf.cpp
  src/formats/fnt.cpp
  src/formats/files.cpp)
target_include_directories(pux_formats PUBLIC src)

# Engine logic reimplemented from Cc.dll / Pickup.exe: docs/engine-scene.md
add_library(pux_engine STATIC
  src/engine/line_test.cpp
  src/engine/scheduler.cpp
  src/engine/ai_graph.cpp)
target_link_libraries(pux_engine PUBLIC pux_formats)

# Cc.dll's code (src/cc) as a native 64-bit library: CC_PORTABLE arithmetic,
# pointers as 32-bit offsets in an arena (src/cc/ptr32.h, src/cc/native/).
# The sources are checked freestanding, as for the drop-in DLL; their C
# runtime and Win32 calls go to the platform layer (native/crt_names.h).
file(GLOB PUX_CC_SOURCES CONFIGURE_DEPENDS src/cc/*.cpp)
list(REMOVE_ITEM PUX_CC_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/cc/dllmain.cpp)
add_library(pux_cc STATIC ${PUX_CC_SOURCES}
  src/cc/native/arena.cpp
  src/cc/native/platform.cpp
  src/cc/native/syms.cpp
  src/cc/native/vtables.cpp)
target_include_directories(pux_cc PUBLIC src)
target_compile_definitions(pux_cc PUBLIC CC_PORTABLE)
# No RTTI on either side: the classes' vtables come from src/cc.
target_compile_options(pux_cc PUBLIC -fno-rtti PRIVATE -w -fno-exceptions -fno-math-errno -ffp-contract=off)
set_source_files_properties(${PUX_CC_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-ffreestanding;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/cc/native/crt_names.h")

# Runs src/cc natively on a disc: loads the towns as the Windows test does,
# draws through a built-in renderer, compares PhLine with src/engine's LineTest
add_executable(pux-cc-native-check tests/cc_native_check.cpp)
target_link_libraries(pux-cc-native-check PRIVATE pux_cc pux_engine)

# The game clock and scheduler on synthetic clocks (no disc)
add_executable(pux-scheduler-check tests/scheduler_check.cpp)
target_link_libraries(pux-scheduler-check PRIVATE pux_engine)

# Checks src/engine against brute-force references on a disc
add_executable(pux-engine-check tests/engine_check.cpp)
target_link_libraries(pux-engine-check PRIVATE pux_engine)

# Parses every .gti/.ccf of a disc (the C++ counterpart of tools/*.py verify)
add_executable(pux-formats-check tests/formats_check.cpp)
target_link_libraries(pux-formats-check PRIVATE pux_formats)

# Town viewer (milestone 1): SDL3 + OpenGL 3.3 core
find_package(SDL3 CONFIG REQUIRED)
add_executable(pux-viewer
  src/viewer/main.cpp
  src/viewer/gl.cpp
  src/viewer/scene_gpu.cpp
  src/viewer/hud.cpp)
target_link_libraries(pux-viewer PRIVATE pux_engine pux_formats SDL3::SDL3)
