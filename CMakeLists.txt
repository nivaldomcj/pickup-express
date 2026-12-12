cmake_minimum_required(VERSION 3.24)
project(pickup_express LANGUAGES C CXX)

# Port of PickUp Express (docs/project/re-feasibility.md, docs/project/stack-research.md).
# Game data is never bundled: every program takes the path of the player's
# own extracted disc.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# SDL3: the system's (Homebrew, a Linux distribution), or with
# PUX_BUNDLED_SDL=ON built from its pinned source release and linked in
# statically (milestone 8.1.4): one SDL version on every platform, a universal
# macOS build, Windows, and packages that need no SDL installed. Before our
# warning options, which are not SDL's.
# The web build (ROADMAP 10.7, docs/port/web.md): configured with emcmake
# (tools/docker/web.sh), always with the bundled SDL; only what a browser or Node runs.
if(EMSCRIPTEN)
  set(PUX_WEB ON)
  set(PUX_BUNDLED_SDL ON CACHE BOOL "" FORCE)
else()
  set(PUX_WEB OFF)
endif()
option(PUX_BUNDLED_SDL "build SDL3 from its pinned source release, statically" OFF)
if(PUX_BUNDLED_SDL)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
  FetchContent_MakeAvailable(SDL3)
else()
  find_package(SDL3 CONFIG REQUIRED)
endif()

include(cmake/vorbis.cmake)
include(cmake/flac.cmake)

# GCC knows the Windows calling conventions only on Windows (clang everywhere,
# where they mean nothing on 64-bit).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT WIN32)
  add_compile_definitions(__cdecl= __stdcall= __thiscall= __fastcall=)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
  # The port reads the original's objects as its machine code does: the same
  # bytes as a word here and a float there (src/game/core.h's at<T>, src/cc's
  # casts). C++'s strict aliasing forbids that, and GCC's optimizer acted on it
  # (the delivery AI read a null pointer, ROADMAP 10.11): no type-based aliasing.
  add_compile_options(-fno-strict-aliasing)
endif()

# The build's name (10.3, docs/project/versioning.md): `git describe --tags --dirty`,
# made again at every build into the build folder (cmake/version.cmake; only
# rewritten when it changes). A build without the repository's .git (the Docker
# builds) is given it: -DPUX_VERSION=<scripts/version.sh's name>.
set(PUX_VERSION "" CACHE STRING "the build's name, when the source has no .git (scripts/version.sh)")
set(PUX_VERSION_DIR ${CMAKE_CURRENT_BINARY_DIR}/version)
set(PUX_VERSION_ARGS -DROOT=${CMAKE_SOURCE_DIR} -DOUT=${PUX_VERSION_DIR} -DPUX_VERSION=${PUX_VERSION}
                     -P ${CMAKE_SOURCE_DIR}/cmake/version.cmake)
execute_process(COMMAND ${CMAKE_COMMAND} ${PUX_VERSION_ARGS})
add_custom_target(pux_version_name COMMAND ${CMAKE_COMMAND} ${PUX_VERSION_ARGS}
                  BYPRODUCTS ${PUX_VERSION_DIR}/pux_version.h ${PUX_VERSION_DIR}/pux-version.txt
                  COMMENT "the build's name" VERBATIM)
add_library(pux_version STATIC src/version/version.cpp)
target_include_directories(pux_version PUBLIC src PRIVATE ${PUX_VERSION_DIR})
add_dependencies(pux_version pux_version_name)

# Asset formats (.gti images, .ccf scenes, .fnt fonts, the exe's icon and data): docs/formats/
add_library(pux_formats STATIC
  src/formats/gti.cpp
  src/formats/ccf.cpp
  src/formats/fnt.cpp
  src/formats/files.cpp
  src/formats/exe_icon.cpp
  src/formats/exe_data.cpp)
target_include_directories(pux_formats PUBLIC src)

# Engine logic reimplemented from Cc.dll / Pickup.exe: docs/engine/engine-scene.md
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
  src/cc/native/stack.cpp
  src/cc/native/syms.cpp
  src/cc/native/vtables.cpp)
target_include_directories(pux_cc PUBLIC src)
target_compile_definitions(pux_cc PUBLIC CC_PORTABLE)
# No RTTI on either side: the classes' vtables come from src/cc.
# The headers' layout checks use offsetof on classes with vtables, deliberately.
target_compile_options(pux_cc PUBLIC -fno-rtti -Wno-invalid-offsetof -Wno-deprecated-copy-with-user-provided-copy PRIVATE -w -fno-exceptions -fno-math-errno -ffp-contract=off)
# Windows (8.1.5): the programs load low and at a fixed address, so the
# stacks Windows gives their threads lie within the arena's 4 GB window above
# the image (src/cc/native/arena.cpp); the main thread's stack is 8 MB, as on
# macOS and Linux (Windows' default is 1 MB); linked statically (no libc++ DLL).
if(WIN32)
  enable_language(RC)
  set(PUX_WIN_RC ${CMAKE_CURRENT_SOURCE_DIR}/src/win/pux.rc)  # the manifest: UTF-8 code page
  target_link_options(pux_cc INTERFACE -static -Wl,--image-base=0x10000 -Wl,--disable-dynamicbase
                      -Wl,--disable-high-entropy-va -Wl,--stack,0x800000)
  target_link_libraries(pux_cc PUBLIC ws2_32 pthread)
endif()
set_source_files_properties(${PUX_CC_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-ffreestanding;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/cc/native/crt_names.h")

if(NOT PUX_WEB)
# Runs src/cc natively on a disc: loads the towns as the Windows test does,
# draws through a built-in renderer, compares PhLine with src/engine's LineTest
add_executable(pux-cc-native-check tests/cc_native_check.cpp)
target_link_libraries(pux-cc-native-check PRIVATE pux_cc pux_engine)

# The game clock and scheduler on synthetic clocks (no disc)
add_executable(pux-scheduler-check tests/scheduler_check.cpp)
target_link_libraries(pux-scheduler-check PRIVATE pux_engine)
endif()

# The port of Pickup.exe's vehicle code (src/vehicle: header templates on
# src/cc, docs/game/vehicle.md); users compile the arithmetic without fused
# multiply-adds, as src/cc does.
add_library(pux_vehicle STATIC src/vehicle/snapshots.cpp src/vehicle/build.cpp)
target_link_libraries(pux_vehicle PUBLIC pux_cc pux_formats)
target_compile_options(pux_vehicle PUBLIC -ffp-contract=off -fno-math-errno)

# The vehicle port against snapshots of the original (pxrec PXSNAP recordings)
if(NOT PUX_WEB)
add_executable(pux-vehicle-snapshot-check tests/vehicle_snapshot_check.cpp)
target_link_libraries(pux-vehicle-snapshot-check PRIVATE pux_vehicle)
endif()

# The game logic of Pickup.exe (src/game; docs/game/pickup-exe.md)
file(GLOB PUX_GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_library(pux_game STATIC ${PUX_GAME_SOURCES})
# TrackNN.flac and .ogg, streamed (cmake/flac.cmake, cmake/vorbis.cmake; 10.8.2)
target_compile_definitions(pux_game PRIVATE PUX_OGG PUX_FLAC)
target_link_libraries(pux_game PRIVATE pux_stb_vorbis pux_dr_flac)
target_include_directories(pux_game PUBLIC src)
target_link_libraries(pux_game PUBLIC pux_vehicle)
file(GLOB PUX_GAME_AREA_CHECKS CONFIGURE_DEPENDS tests/game_headers_*.cpp)
add_executable(pux-game-headers-check tests/game_headers_check.cpp ${PUX_GAME_AREA_CHECKS})
# The generated list of pending callees follows the areas' own files:
# regenerated before every build of the game library, by a CMake script (no
# Python needed; tools/re/game_lists.py also writes the substitution build's).
add_custom_target(pux_game_lists COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake
                  COMMENT "game port: include lists" VERBATIM)
add_dependencies(pux_game pux_game_lists)
execute_process(COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake)
# The relay for network play over the Internet (src/relay, 7.8): pux-relay [port]
if(NOT PUX_WEB)
add_executable(pux-relay src/relay/main.cpp ${PUX_WIN_RC})
target_link_libraries(pux-relay PRIVATE pux_version)
if(WIN32)
  target_link_libraries(pux-relay PRIVATE ws2_32)
  target_link_options(pux-relay PRIVATE -static)
endif()
endif()

# The CD music as Ogg Vorbis (10.7.5): pux-oggenc encodes a track of the player's
# image (the web page's workers; natively with PUX_OGGENC); pux-ogg-check decodes
# one as the game does and compares it with the track's WAV.
add_executable(pux-ogg-check tests/ogg_check.cpp)
target_link_libraries(pux-ogg-check PRIVATE pux_stb_vorbis)
if(TARGET pux_vorbis)
  add_executable(pux-oggenc src/oggenc/main.cpp)
  target_link_libraries(pux-oggenc PRIVATE pux_vorbis)
endif()

# The CD music as FLAC (10.8): pux-install encodes it (libFLAC, cmake/flac.cmake);
# pux-flac-check decodes a track as the game does (dr_flac) and compares it with
# the track's WAV, sample for sample.
add_executable(pux-flac-check tests/flac_check.cpp)
target_link_libraries(pux-flac-check PRIVATE pux_dr_flac)
# libFLAC's own log, exp and cosf (src/flac/math.c) against the C library's.
add_executable(pux-flac-math-check tests/flac_math_check.c)
target_include_directories(pux-flac-math-check PRIVATE src)
target_link_libraries(pux-flac-math-check PRIVATE pux_flac)

# The game folder from the player's copy (src/install, 8.2.2): pux-install <copy> <game folder>
add_executable(pux-install src/install/main.cpp ${PUX_WIN_RC})
target_link_libraries(pux-install PRIVATE pux_formats pux_version pux_flac)
if(NOT WIN32 AND NOT PUX_WEB)
  find_package(Threads REQUIRED)  # the tracks encoded a thread each
  target_link_libraries(pux-install PRIVATE Threads::Threads)
endif()
if(WIN32)
  target_link_options(pux-install PRIVATE -static)
endif()

# PUE1, the Swedish release (ROADMAP 10.4): its own copy of the game and the
# vehicle code (src/pue1/game, src/pue1/vehicle, namespace pux::pue1), built
# from src/pue1 before src, so their "game/..." and "vehicle/..." includes find
# the copy; PRIVATE, so no PT-BR target ever sees those headers.
add_library(pux_vehicle_pue1 STATIC src/pue1/vehicle/snapshots.cpp src/pue1/vehicle/build.cpp)
target_include_directories(pux_vehicle_pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux_vehicle_pue1 PUBLIC pux_cc pux_formats)
target_compile_options(pux_vehicle_pue1 PUBLIC -ffp-contract=off -fno-math-errno)
file(GLOB PUX_GAME_PUE1_SOURCES CONFIGURE_DEPENDS src/pue1/game/*.cpp)
add_library(pux_game_pue1 STATIC ${PUX_GAME_PUE1_SOURCES})
# TrackNN.flac and .ogg, streamed (cmake/flac.cmake, cmake/vorbis.cmake; 10.8.2)
target_compile_definitions(pux_game_pue1 PRIVATE PUX_OGG PUX_FLAC)
target_link_libraries(pux_game_pue1 PRIVATE pux_stb_vorbis pux_dr_flac)
target_include_directories(pux_game_pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux_game_pue1 PUBLIC pux_vehicle_pue1)
add_custom_target(pux_game_pue1_lists COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -DTREE=src/pue1/game -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake
                  COMMENT "game port (PUE1): include lists" VERBATIM)
add_dependencies(pux_game_pue1 pux_game_pue1_lists)
# Its headers check: tests/game_headers_*.cpp copied to tests/pue1 for pux::pue1::game.
file(GLOB PUX_GAME_PUE1_CHECKS CONFIGURE_DEPENDS tests/pue1/game_headers_*.cpp)
add_executable(pux-game-headers-check-pue1 tests/pue1/game_headers_check.cpp ${PUX_GAME_PUE1_CHECKS})
target_include_directories(pux-game-headers-check-pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux-game-headers-check-pue1 PRIVATE pux_game_pue1)
execute_process(COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -DTREE=src/pue1/game -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake)

# PUE2, the English/Swedish release (ROADMAP 10.5): the same again, its own copy
# of PT-BR's game and vehicle code (src/pue2/game, src/pue2/vehicle, namespace
# pux::pue2; 10.5.4), src/pue2 first on the include path, privately.
add_library(pux_vehicle_pue2 STATIC src/pue2/vehicle/snapshots.cpp src/pue2/vehicle/build.cpp)
target_include_directories(pux_vehicle_pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux_vehicle_pue2 PUBLIC pux_cc pux_formats)
target_compile_options(pux_vehicle_pue2 PUBLIC -ffp-contract=off -fno-math-errno)
file(GLOB PUX_GAME_PUE2_SOURCES CONFIGURE_DEPENDS src/pue2/game/*.cpp)
add_library(pux_game_pue2 STATIC ${PUX_GAME_PUE2_SOURCES})
# TrackNN.flac and .ogg, streamed (cmake/flac.cmake, cmake/vorbis.cmake; 10.8.2)
target_compile_definitions(pux_game_pue2 PRIVATE PUX_OGG PUX_FLAC)
target_link_libraries(pux_game_pue2 PRIVATE pux_stb_vorbis pux_dr_flac)
target_include_directories(pux_game_pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux_game_pue2 PUBLIC pux_vehicle_pue2)
add_custom_target(pux_game_pue2_lists COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -DTREE=src/pue2/game -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake
                  COMMENT "game port (PUE2): include lists" VERBATIM)
add_dependencies(pux_game_pue2 pux_game_pue2_lists)
# Its headers check: tests/game_headers_*.cpp copied to tests/pue2 for pux::pue2::game.
file(GLOB PUX_GAME_PUE2_CHECKS CONFIGURE_DEPENDS tests/pue2/game_headers_*.cpp)
add_executable(pux-game-headers-check-pue2 tests/pue2/game_headers_check.cpp ${PUX_GAME_PUE2_CHECKS})
target_include_directories(pux-game-headers-check-pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux-game-headers-check-pue2 PRIVATE pux_game_pue2)
execute_process(COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -DTREE=src/pue2/game -P ${CMAKE_SOURCE_DIR}/cmake/game_lists.cmake)

# The game itself, natively (src/game_main): pux-game <game folder>. One
# program for every release: main.cpp hashes the folder's Pickup.exe and runs
# that release's game code, the runner (run.inc) compiled once per tree.
add_library(pux_game_run_pue1 OBJECT src/game_main/run_pue1.cpp)
target_include_directories(pux_game_run_pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux_game_run_pue1 PRIVATE pux_game_pue1 pux_render_gl pux_version)
add_library(pux_game_run_pue2 OBJECT src/game_main/run_pue2.cpp)
target_include_directories(pux_game_run_pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux_game_run_pue2 PRIVATE pux_game_pue2 pux_render_gl pux_version)
# The crash log (ROADMAP 10.10, src/crash): pux-game's report when it crashes.
add_library(pux_crash STATIC src/crash/crash.cpp src/crash/crash_posix.cpp src/crash/crash_windows.cpp)
target_include_directories(pux_crash PUBLIC src)
target_link_libraries(pux_crash PUBLIC ${CMAKE_DL_LIBS})
target_link_libraries(pux_game_run_pue1 PRIVATE pux_crash)
target_link_libraries(pux_game_run_pue2 PRIVATE pux_crash)
add_executable(pux-game src/game_main/main.cpp src/game_main/run_ptbr.cpp ${PUX_WIN_RC})
# Windows: the game's own icon for pux-game.exe (Explorer, the taskbar, its
# shortcut), from the player's copy: PUX_GAME_ICON=<an .ico>, pux-install's
# pux-icon.ico (install.ps1 sets it after making the game folder). Never a file
# of the repository.
set(PUX_GAME_ICON "" CACHE FILEPATH "Windows: an .ico linked into pux-game.exe (the game's, from the player's copy)")
if(WIN32 AND PUX_GAME_ICON)
  file(TO_CMAKE_PATH "${PUX_GAME_ICON}" pux_icon)
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/pux-game-icon.rc "1 ICON \"${pux_icon}\"\n")
  target_sources(pux-game PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/pux-game-icon.rc)
endif()
set_target_properties(pux-game PROPERTIES WIN32_EXECUTABLE ON)  # Windows: no console window (SDL_main)
target_link_libraries(pux-game PRIVATE pux_game pux_game_run_pue1 pux_game_pue1 pux_game_run_pue2 pux_game_pue2 pux_render_gl pux_version pux_crash)
if(NOT PUX_WEB)
# The crash log's check (no disc): crashes of its own, each report read back
add_executable(pux-crash-check tests/crash_check.cpp ${PUX_WIN_RC})
target_link_libraries(pux-crash-check PRIVATE pux_crash pux_cc pux_version)
endif()
target_link_libraries(pux-game-headers-check PRIVATE pux_game)
# The native CD music emulation on synthetic tracks (src/game/sys_cd.cpp)
add_executable(pux-game-cd-check tests/game_cd_check.cpp)
target_link_libraries(pux-game-cd-check PRIVATE pux_game pux_flac)
add_executable(pux-game-sound-check tests/game_sound_check.cpp)
target_link_libraries(pux-game-sound-check PRIVATE pux_game)
add_executable(pux-game-clock-check tests/game_clock_check.cpp)
target_link_libraries(pux-game-clock-check PRIVATE pux_game pux_engine)
if(NOT PUX_WEB)
add_executable(pux-vehicle-replay-check-pue1 tests/pue1/vehicle_replay_check.cpp)
target_include_directories(pux-vehicle-replay-check-pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux-vehicle-replay-check-pue1 PRIVATE pux_vehicle_pue1)
add_executable(pux-vehicle-snapshot-check-pue1 tests/pue1/vehicle_snapshot_check.cpp)
target_include_directories(pux-vehicle-snapshot-check-pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux-vehicle-snapshot-check-pue1 PRIVATE pux_vehicle_pue1)
endif()
add_executable(pux-game-clock-check-pue1 tests/pue1/game_clock_check.cpp)
target_include_directories(pux-game-clock-check-pue1 BEFORE PRIVATE src/pue1)
target_link_libraries(pux-game-clock-check-pue1 PRIVATE pux_game_pue1 pux_engine)
if(NOT PUX_WEB)
add_executable(pux-vehicle-replay-check-pue2 tests/pue2/vehicle_replay_check.cpp)
target_include_directories(pux-vehicle-replay-check-pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux-vehicle-replay-check-pue2 PRIVATE pux_vehicle_pue2)
add_executable(pux-vehicle-snapshot-check-pue2 tests/pue2/vehicle_snapshot_check.cpp)
target_include_directories(pux-vehicle-snapshot-check-pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux-vehicle-snapshot-check-pue2 PRIVATE pux_vehicle_pue2)
endif()
add_executable(pux-game-clock-check-pue2 tests/pue2/game_clock_check.cpp)
target_include_directories(pux-game-clock-check-pue2 BEFORE PRIVATE src/pue2)
target_link_libraries(pux-game-clock-check-pue2 PRIVATE pux_game_pue2 pux_engine)

if(NOT PUX_WEB)
# A recording of the original replayed in our engine for the player's car
add_executable(pux-vehicle-replay-check tests/vehicle_replay_check.cpp)
target_link_libraries(pux-vehicle-replay-check PRIVATE pux_vehicle)

# The native chain without a window: town, car, scheduler, vehicle code
add_executable(pux-vehicle-drive-check tests/vehicle_drive_check.cpp)
target_link_libraries(pux-vehicle-drive-check PRIVATE pux_vehicle pux_engine)

# Checks src/engine against brute-force references on a disc
add_executable(pux-engine-check tests/engine_check.cpp)
target_link_libraries(pux-engine-check PRIVATE pux_engine)
endif()

# Parses every .gti/.ccf of a disc (the C++ counterpart of tools/*.py verify)
add_executable(pux-formats-check tests/formats_check.cpp)
target_link_libraries(pux-formats-check PRIVATE pux_formats)

# pux-exe.dat (10.6.1): the exe's data window written and read back, on each disc
add_executable(pux-exe-data-check tests/exe_data_check.cpp)
target_link_libraries(pux-exe-data-check PRIVATE pux_formats)

if(NOT PUX_WEB)
# Town viewer (milestone 1): SDL3 + OpenGL 3.3 core. On Windows (8.6) a console
# program like the other tools: the C++ runtime linked in (-static, no libc++ or
# libunwind DLL) and the UTF-8 manifest (the disc's Swedish file names).
add_executable(pux-viewer
  src/viewer/main.cpp
  src/viewer/gl.cpp
  src/viewer/scene_gpu.cpp
  src/viewer/hud.cpp
  ${PUX_WIN_RC})
target_link_libraries(pux-viewer PRIVATE pux_engine pux_formats SDL3::SDL3)
if(WIN32)
  target_link_options(pux-viewer PRIVATE -static)
endif()

# Drive a car around a town (milestone 3): the viewer's renderer, src/cc, the
# ported vehicle code and scheduler
add_executable(pux-drive
  src/drive/main.cpp
  src/viewer/gl.cpp
  src/viewer/scene_gpu.cpp
  src/viewer/hud.cpp
  ${PUX_WIN_RC})
target_link_libraries(pux-drive PRIVATE pux_vehicle pux_engine pux_formats SDL3::SDL3)
if(WIN32)
  target_link_options(pux-drive PRIVATE -static)
endif()
endif()

# The game's renderer device (src/render, docs/project/stack-research.md "Decisions for
# milestone 4"): gtModern's OpenGL drawing as a native GtDevice on SDL3,
# registered with src/cc's plugin loader. GL functions come through SDL.
add_library(pux_render_gl STATIC src/render/gtgl.cpp)
target_link_libraries(pux_render_gl PUBLIC pux_cc SDL3::SDL3)

# The device through GtOpenDevice in a hidden window, read back (no disc)
if(NOT PUX_WEB)
add_executable(pux-gtgl-check tests/gtgl_check.cpp)
target_link_libraries(pux-gtgl-check PRIVATE pux_render_gl)
endif()

if(PUX_WEB)
  include(cmake/web.cmake)
endif()
