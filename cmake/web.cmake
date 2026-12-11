# The web build's targets and link options (ROADMAP 10.7, docs/port/web.md), included
# by CMakeLists.txt when configured with emcmake (PUX_WEB). tools/docker/web.sh builds it.
#
# Exceptions: Emscripten catches them only in code compiled and linked with -fexceptions,
# its JavaScript-based handling: each call that may throw goes through a JavaScript
# wrapper (invoke_*), and Asyncify cannot wind the game's loop back through those
# (a "function signature mismatch" at the first frame, 10.7.2). So only the readers
# (src/formats, which catch their own), the installer and the checks are compiled with
# it; the game, the engine and the runner never throw and are compiled without.

# No static data below 1 MB: no Windows program has any below 64 KB, and the original's
# code may take a small number for a resource id rather than a pointer.
set(PUX_WEB_BASE -sGLOBAL_BASE=1MB -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=8MB)

target_compile_options(pux_formats PRIVATE -fexceptions)

# Checks and tools run by Node with the host's files (NODERAWFS):
# tools/docker/web.sh node <program> [args].
set(PUX_WEB_NODE_PROGRAMS pux-exe-data-check pux-formats-check pux-install pux-game-cd-check
    pux-game-clock-check pux-game-clock-check-pue1 pux-game-clock-check-pue2
    pux-game-headers-check pux-game-headers-check-pue1 pux-game-headers-check-pue2 pux-oggenc pux-ogg-check)
foreach(t ${PUX_WEB_NODE_PROGRAMS})
  target_compile_options(${t} PRIVATE -fexceptions)
  target_link_options(${t} PRIVATE ${PUX_WEB_BASE} -fexceptions -sNODERAWFS=1 -sENVIRONMENT=node -sEXIT_RUNTIME=1)
endforeach()

# The game in a browser (10.7.2): the original's loop unwound at each frame by
# Asyncify (src/web/yield.h); the renderer on WebGL2 (src/render/gtgl_webgl.h); a
# module the page (web/) starts once the game's files are in its file system.
target_sources(pux_cc PRIVATE src/web/yield.cpp src/web/music.cpp src/web/net.cpp)
target_sources(pux_render_gl PRIVATE src/render/gtgl_webgl.cpp)
# EMULATE_FUNCTION_POINTER_CASTS: the game calls its vtables' slots with the types each
# call site assumes (vcall<void> on a slot that returns bool, src/game/core.h), as the
# original's x86 code does; WebAssembly traps on a call whose type differs from the
# callee's ("function signature mismatch", 10.7.2), x86 and ARM do not. With it every
# indirect call goes through one type, as on x86.
# -O1 for the link's own optimizer (wasm-opt; the C++ is compiled at -O3): with both
# passes above, Emscripten 7.0.4's wasm-opt aborts at -O2, -O3 and -Os (an assertion in
# Binaryen's mixed_arena.h, 2026-12-10).
target_link_options(pux-game PRIVATE ${PUX_WEB_BASE} $<$<CONFIG:Release>:-O1>
  -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=1MB -sEMULATE_FUNCTION_POINTER_CASTS=1
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createPuxGame -sENVIRONMENT=web
  -sINVOKE_RUN=0 -sEXIT_RUNTIME=1 -sFORCE_FILESYSTEM=1 -sINITIAL_MEMORY=128MB
  "-sEXPORTED_RUNTIME_METHODS=FS,ENV,IDBFS,callMain,addRunDependency,removeRunDependency,requestFullscreen"
  -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -lidbfs.js --profiling-funcs)
# WEB_FLAVOR=debug (tools/docker/web.sh): Emscripten's checks.
option(PUX_WEB_DEBUG "the web build with Emscripten's assertions" OFF)
if(PUX_WEB_DEBUG)
  target_link_options(pux-game PRIVATE -sASSERTIONS=2 -sSTACK_OVERFLOW_CHECK=2 -g2)
endif()
set_target_properties(pux-game PROPERTIES SUFFIX .mjs)

# The site's folder (build/site): the page and its scripts (web/), the game's module.
file(GLOB PUX_WEB_PAGE CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/web/*)
add_custom_target(pux-site ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/site
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PUX_WEB_PAGE} ${CMAKE_BINARY_DIR}/site/
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_BINARY_DIR}/pux-game.mjs ${CMAKE_BINARY_DIR}/pux-game.wasm
          ${CMAKE_BINARY_DIR}/site/
  # The licenses, linked from the page (10.8.3); LICENSE as .txt for a browser to show.
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_BINARY_DIR}/site/LICENSE.txt
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/THIRD-PARTY-LICENSES.md ${CMAKE_BINARY_DIR}/site/
  DEPENDS pux-game ${PUX_WEB_PAGE} ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_SOURCE_DIR}/THIRD-PARTY-LICENSES.md
  COMMENT "the site's folder" VERBATIM)

# The page's installer (10.7.3): pux-install as a module for a Web Worker
# (web/install-worker.js), reading the dropped files through WORKERFS.
add_executable(pux-install-web src/install/main.cpp)
target_link_libraries(pux-install-web PRIVATE pux_formats pux_version pux_flac)
target_compile_options(pux-install-web PRIVATE -fexceptions)
target_link_options(pux-install-web PRIVATE ${PUX_WEB_BASE} -fexceptions
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createPuxInstall -sENVIRONMENT=worker
  -sINVOKE_RUN=0 -sEXIT_RUNTIME=1 -sFORCE_FILESYSTEM=1 -lworkerfs.js "-sEXPORTED_RUNTIME_METHODS=FS,WORKERFS,callMain")
set_target_properties(pux-install-web PROPERTIES SUFFIX .mjs)
add_custom_command(TARGET pux-install-web POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/site
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_BINARY_DIR}/pux-install-web.mjs ${CMAKE_BINARY_DIR}/pux-install-web.wasm
          ${CMAKE_BINARY_DIR}/site/ VERBATIM)
add_dependencies(pux-site pux-install-web)

# The page's music encoder (10.7.5): pux-oggenc as a module for Web Workers
# (web/music-worker.js), reading the dropped image through WORKERFS.
add_executable(pux-oggenc-web src/oggenc/main.cpp)
target_link_libraries(pux-oggenc-web PRIVATE pux_vorbis)
target_link_options(pux-oggenc-web PRIVATE ${PUX_WEB_BASE}
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createPuxOggenc -sENVIRONMENT=worker
  -sINVOKE_RUN=0 -sEXIT_RUNTIME=1 -sFORCE_FILESYSTEM=1 -lworkerfs.js "-sEXPORTED_RUNTIME_METHODS=FS,WORKERFS,callMain")
set_target_properties(pux-oggenc-web PROPERTIES SUFFIX .mjs)
add_custom_command(TARGET pux-oggenc-web POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/site
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_BINARY_DIR}/pux-oggenc-web.mjs ${CMAKE_BINARY_DIR}/pux-oggenc-web.wasm
          ${CMAKE_BINARY_DIR}/site/ VERBATIM)
add_dependencies(pux-site pux-oggenc-web)
