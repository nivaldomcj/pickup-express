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
# The headers' layout checks use offsetof on classes with vtables, deliberately.
target_compile_options(pux_cc PUBLIC -fno-rtti -Wno-invalid-offsetof -Wno-deprecated-copy-with-user-provided-copy PRIVATE -w -fno-exceptions -fno-math-errno -ffp-contract=off)
set_source_files_properties(${PUX_CC_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-ffreestanding;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/cc/native/crt_names.h")

# Runs src/cc natively on a disc: loads the towns as the Windows test does,
# draws through a built-in renderer, compares PhLine with src/engine's LineTest
add_executable(pux-cc-native-check tests/cc_native_check.cpp)
target_link_libraries(pux-cc-native-check PRIVATE pux_cc pux_engine)

# The game clock and scheduler on synthetic clocks (no disc)
add_executable(pux-scheduler-check tests/scheduler_check.cpp)
target_link_libraries(pux-scheduler-check PRIVATE pux_engine)

# The port of Pickup.exe's vehicle code (src/vehicle: header templates on
# src/cc, docs/vehicle.md); users compile the arithmetic without fused
# multiply-adds, as src/cc does.
add_library(pux_vehicle STATIC src/vehicle/snapshots.cpp src/vehicle/build.cpp)
target_link_libraries(pux_vehicle PUBLIC pux_cc pux_formats)
target_compile_options(pux_vehicle PUBLIC -ffp-contract=off -fno-math-errno)

# The vehicle port against snapshots of the original (pxrec PXSNAP recordings)
add_executable(pux-vehicle-snapshot-check tests/vehicle_snapshot_check.cpp)
target_link_libraries(pux-vehicle-snapshot-check PRIVATE pux_vehicle)

# The game logic of Pickup.exe (src/game; docs/pickup-exe.md)
file(GLOB PUX_GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_library(pux_game STATIC ${PUX_GAME_SOURCES})
target_include_directories(pux_game PUBLIC src)
target_link_libraries(pux_game PUBLIC pux_vehicle)
file(GLOB PUX_GAME_AREA_CHECKS CONFIGURE_DEPENDS tests/game_headers_*.cpp)
add_executable(pux-game-headers-check tests/game_headers_check.cpp ${PUX_GAME_AREA_CHECKS})
# The generated include lists (pending callees, substitution tables) follow the
# areas' own files: regenerated before every build of the game library.
add_custom_target(pux_game_lists COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tools/re/game_lists.py
                  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} COMMENT "game port: include lists" VERBATIM)
add_dependencies(pux_game pux_game_lists)
execute_process(COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tools/re/game_lists.py)
# The relay for network play over the Internet (src/relay, 7.8): pux-relay [port]
add_executable(pux-relay src/relay/main.cpp)

# The game itself, natively (src/game_main): pux-game <game folder>
add_executable(pux-game src/game_main/main.cpp)
target_link_libraries(pux-game PRIVATE pux_game pux_render_gl)
target_link_libraries(pux-game-headers-check PRIVATE pux_game)
# The native CD music emulation on synthetic tracks (src/game/sys_cd.cpp)
add_executable(pux-game-cd-check tests/game_cd_check.cpp)
target_link_libraries(pux-game-cd-check PRIVATE pux_game)
add_executable(pux-game-clock-check tests/game_clock_check.cpp)
target_link_libraries(pux-game-clock-check PRIVATE pux_game pux_engine)

# A recording of the original replayed in our engine for the player's car
add_executable(pux-vehicle-replay-check tests/vehicle_replay_check.cpp)
target_link_libraries(pux-vehicle-replay-check PRIVATE pux_vehicle)

# The native chain without a window: town, car, scheduler, vehicle code
add_executable(pux-vehicle-drive-check tests/vehicle_drive_check.cpp)
target_link_libraries(pux-vehicle-drive-check PRIVATE pux_vehicle pux_engine)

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

# Drive a car around a town (milestone 3): the viewer's renderer, src/cc, the
# ported vehicle code and scheduler
add_executable(pux-drive
  src/drive/main.cpp
  src/viewer/gl.cpp
  src/viewer/scene_gpu.cpp
  src/viewer/hud.cpp)
target_link_libraries(pux-drive PRIVATE pux_vehicle pux_engine pux_formats SDL3::SDL3)

# The game's renderer device (src/render, docs/stack-research.md "Decisions for
# milestone 4"): gtModern's OpenGL drawing as a native GtDevice on SDL3,
# registered with src/cc's plugin loader. GL functions come through SDL.
add_library(pux_render_gl STATIC src/render/gtgl.cpp)
target_link_libraries(pux_render_gl PUBLIC pux_cc SDL3::SDL3)

# The device through GtOpenDevice in a hidden window, read back (no disc)
add_executable(pux-gtgl-check tests/gtgl_check.cpp)
target_link_libraries(pux-gtgl-check PRIVATE pux_render_gl)
