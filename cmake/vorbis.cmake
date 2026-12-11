# Ogg Vorbis for the CD music (ROADMAP 10.7.5, docs/game/cd-music.md): the game
# decodes Music/TrackNN.ogg with stb_vorbis (public domain or MIT), every build; the web
# page encodes the player's tracks with libvorbis (BSD), in pux-oggenc, built for
# the web and, with PUX_OGGENC, natively. Pinned like SDL: a release or commit and
# its SHA-256 (the xiph tarballs' as xiph.org's SHA256SUMS lists them).
include(FetchContent)

FetchContent_Declare(stb_vorbis
  URL https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_vorbis.c
  URL_HASH SHA256=97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764
  DOWNLOAD_NO_EXTRACT ON)
FetchContent_MakeAvailable(stb_vorbis)
# v1.25; the decoder of a file in memory (the game streams it: stb_vorbis_open_memory,
# 10.8.2), its declarations taken from the file itself (STB_VORBIS_HEADER_ONLY).
add_library(pux_stb_vorbis STATIC ${stb_vorbis_SOURCE_DIR}/stb_vorbis.c)
target_include_directories(pux_stb_vorbis INTERFACE ${stb_vorbis_SOURCE_DIR})
target_compile_definitions(pux_stb_vorbis PRIVATE STB_VORBIS_NO_PUSHDATA_API STB_VORBIS_NO_STDIO)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(pux_stb_vorbis PRIVATE -w)
elseif(MSVC)
  target_compile_options(pux_stb_vorbis PRIVATE /w)
endif()

option(PUX_OGGENC "build pux-oggenc (libogg, libvorbis) natively too" OFF)
if(PUX_WEB OR PUX_OGGENC)
  FetchContent_Declare(libogg
    URL https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.gz
    URL_HASH SHA256=83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638
    DOWNLOAD_EXTRACT_TIMESTAMP ON SOURCE_SUBDIR no-cmake)
  FetchContent_Declare(libvorbis
    URL https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.gz
    URL_HASH SHA256=0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab
    DOWNLOAD_EXTRACT_TIMESTAMP ON SOURCE_SUBDIR no-cmake)
  # Their sources only: SOURCE_SUBDIR names no folder, so their own CMake files
  # (which install and look for each other) are not read.
  FetchContent_MakeAvailable(libogg libvorbis)
  # libogg's configured header: the fixed-size types from <stdint.h>.
  set(PUX_OGG_CONFIG ${CMAKE_BINARY_DIR}/ogg-config/ogg/config_types.h)
  file(WRITE ${PUX_OGG_CONFIG}.new
    "#ifndef __CONFIG_TYPES_H__\n#define __CONFIG_TYPES_H__\n#include <stdint.h>\n"
    "typedef int16_t ogg_int16_t;\ntypedef uint16_t ogg_uint16_t;\ntypedef int32_t ogg_int32_t;\n"
    "typedef uint32_t ogg_uint32_t;\ntypedef int64_t ogg_int64_t;\ntypedef uint64_t ogg_uint64_t;\n#endif\n")
  file(COPY_FILE ${PUX_OGG_CONFIG}.new ${PUX_OGG_CONFIG} ONLY_IF_DIFFERENT)
  add_library(pux_ogg STATIC ${libogg_SOURCE_DIR}/src/bitwise.c ${libogg_SOURCE_DIR}/src/framing.c)
  target_include_directories(pux_ogg PUBLIC ${libogg_SOURCE_DIR}/include ${CMAKE_BINARY_DIR}/ogg-config)
  set(PUX_VORBIS_SOURCES mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0
      res0 mapping0 registry codebook sharedbook lookup bitrate vorbisenc)
  list(TRANSFORM PUX_VORBIS_SOURCES PREPEND ${libvorbis_SOURCE_DIR}/lib/)
  list(TRANSFORM PUX_VORBIS_SOURCES APPEND .c)
  add_library(pux_vorbis STATIC ${PUX_VORBIS_SOURCES})
  target_include_directories(pux_vorbis PUBLIC ${libvorbis_SOURCE_DIR}/include PRIVATE ${libvorbis_SOURCE_DIR}/lib)
  target_link_libraries(pux_vorbis PUBLIC pux_ogg)
  foreach(t pux_ogg pux_vorbis)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(${t} PRIVATE -w)
    elseif(MSVC)
      target_compile_options(${t} PRIVATE /w)
    endif()
  endforeach()
  if(NOT WIN32)
    target_link_libraries(pux_vorbis PUBLIC m)
  endif()
endif()
