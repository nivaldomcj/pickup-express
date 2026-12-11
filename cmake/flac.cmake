# FLAC for the CD music (ROADMAP 10.8, docs/game/cd-music.md): pux-install encodes
# the player's tracks as Music/TrackNN.flac with libFLAC (BSD-3-Clause), every
# native build; the game decodes them with dr_flac (public domain or MIT-0). Pinned
# like SDL and libvorbis: libFLAC's release tarball and its SHA-256 as xiph.org's
# SHA256SUMS.txt lists it; dr_flac by its commit and SHA-256.
include(FetchContent)

# dr_flac v0.13.4 and the two fixes after it (a division by zero in seeking, an
# undefined behaviour), 2026-11-16; one header, its implementation in pux_dr_flac.
FetchContent_Declare(dr_flac
  URL https://raw.githubusercontent.com/mackron/dr_libs/09e1d68709127b32e74c0029e04198df6ee0b4b2/dr_flac.h
  URL_HASH SHA256=bd569c910a7c465e481fd50af84e2871e81e2154e30ac510d98f953cc0d5a546
  DOWNLOAD_NO_EXTRACT ON)
FetchContent_MakeAvailable(dr_flac)
set(PUX_DR_FLAC_C ${CMAKE_BINARY_DIR}/dr_flac/dr_flac.c)
file(WRITE ${PUX_DR_FLAC_C}.new "#define DR_FLAC_IMPLEMENTATION\n#include \"dr_flac.h\"\n")
file(COPY_FILE ${PUX_DR_FLAC_C}.new ${PUX_DR_FLAC_C} ONLY_IF_DIFFERENT)
add_library(pux_dr_flac STATIC ${PUX_DR_FLAC_C})
# Its own file reading is not used (the callers open the files), nor its wide-character one.
target_compile_definitions(pux_dr_flac PUBLIC DR_FLAC_NO_STDIO DR_FLAC_NO_WCHAR)
target_include_directories(pux_dr_flac PUBLIC ${dr_flac_SOURCE_DIR})

# libFLAC 1.5.0 (2025-02-11), its sources only (SOURCE_SUBDIR names no folder, so its
# own CMake files are not read): the encoder, and the decoder its verify mode uses.
FetchContent_Declare(libflac
  URL https://downloads.xiph.org/releases/flac/flac-1.5.0.tar.xz
  URL_HASH SHA256=f2c1c76592a82ffff8413ba3c4a1299b6c7ab06c734dee03fd88630485c2b920
  DOWNLOAD_NO_EXTRACT ON SOURCE_SUBDIR no-cmake)
FetchContent_MakeAvailable(libflac)
# Unpacked here, not by FetchContent: three of its test files have non-ASCII names
# (test/flac-to-flac-metadata-test-files/Prøve.flac and two others), which CMake's
# extraction refuses in a C locale ("Pathname can't be converted from UTF-8 to current
# locale", found 2026-12-10 in the Windows cross-build's container). On Linux it runs
# in C.UTF-8 (glibc's built-in UTF-8 locale since 2.35, and Debian's and Fedora's
# before); macOS and Windows extract the names as they are.
set(PUX_LIBFLAC_DIR ${CMAKE_BINARY_DIR}/libflac-unpacked/flac-1.5.0)
if(NOT EXISTS ${PUX_LIBFLAC_DIR}/src/libFLAC/stream_encoder.c)
  set(PUX_UTF8_ENV)
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(PUX_UTF8_ENV ${CMAKE_COMMAND} -E env LC_ALL=C.UTF-8)
  endif()
  file(REMOVE_RECURSE ${CMAKE_BINARY_DIR}/libflac-unpacked)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/libflac-unpacked)
  execute_process(COMMAND ${PUX_UTF8_ENV} ${CMAKE_COMMAND} -E tar xf ${libflac_SOURCE_DIR}/flac-1.5.0.tar.xz
                  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/libflac-unpacked RESULT_VARIABLE PUX_FLAC_UNPACKED)
  if(NOT PUX_FLAC_UNPACKED EQUAL 0 OR NOT EXISTS ${PUX_LIBFLAC_DIR}/src/libFLAC/stream_encoder.c)
    message(FATAL_ERROR "libFLAC: ${libflac_SOURCE_DIR}/flac-1.5.0.tar.xz could not be unpacked")
  endif()
endif()
# Its configuration, written here (config.cmake.h.in's settings): no assembly, no
# x86 or NEON intrinsics, no threads of its own, no Ogg. Plain C on every target, so
# the same track encodes to the same bytes on arm64 and x86_64, macOS, Linux and
# Windows (the SIMD routines compute the predictors' floats in another order; the C
# libraries' math functions are replaced below); the tracks are encoded a thread
# each by pux-install instead.
set(PUX_FLAC_CONFIG ${CMAKE_BINARY_DIR}/flac-config/config.h)
file(WRITE ${PUX_FLAC_CONFIG}.new
  "#define CPU_IS_BIG_ENDIAN 0\n#define WORDS_BIGENDIAN 0\n#define ENABLE_64_BIT_WORDS 0\n"
  "#define FLAC__HAS_OGG 0\n#define OGG_FOUND 0\n#define FLAC__HAS_X86INTRIN 0\n#define FLAC__HAS_NEONINTRIN 0\n"
  "#define FLAC__HAS_A64NEONINTRIN 0\n#define FLAC__NO_ASM 1\n#define HAVE_LROUND 1\n#define HAVE_STDINT_H 1\n"
  "#define HAVE_INTTYPES_H 1\n#define HAVE_FSEEKO 1\n#define HAVE_STDLIB_H 1\n#define HAVE_STRING_H 1\n#define PACKAGE_VERSION \"1.5.0\"\n")
file(COPY_FILE ${PUX_FLAC_CONFIG}.new ${PUX_FLAC_CONFIG} ONLY_IF_DIFFERENT)
set(PUX_FLAC_SOURCES bitmath bitreader bitwriter cpu crc float format md5 memory metadata_iterators
    metadata_object stream_decoder stream_encoder stream_encoder_framing)
list(TRANSFORM PUX_FLAC_SOURCES PREPEND ${PUX_LIBFLAC_DIR}/src/libFLAC/)
list(TRANSFORM PUX_FLAC_SOURCES APPEND .c)
# The encoder's floating-point choices (its apodization windows, its estimates of a
# residual's bits) call log, exp and cosf, whose last bits differ between C libraries:
# Windows' UCRT encoded 2 of PT-BR's 6 tracks into other bytes than macOS's and glibc's
# (10.8.5). So window.c, fixed.c and lpc.c are compiled from copies with those calls
# renamed to src/flac/math.c's, made of plain arithmetic: the same bytes everywhere.
foreach(f window fixed lpc)
  file(READ ${PUX_LIBFLAC_DIR}/src/libFLAC/${f}.c text)
  string(REGEX REPLACE "([^A-Za-z0-9_])(log|exp|cosf)[ \t]*[(]" "\\1pux_flac_\\2(" text "${text}")
  file(WRITE ${CMAKE_BINARY_DIR}/flac-src/${f}.c.new "${text}")
  file(COPY_FILE ${CMAKE_BINARY_DIR}/flac-src/${f}.c.new ${CMAKE_BINARY_DIR}/flac-src/${f}.c ONLY_IF_DIFFERENT)
  list(APPEND PUX_FLAC_SOURCES ${CMAKE_BINARY_DIR}/flac-src/${f}.c)
  set_source_files_properties(${CMAKE_BINARY_DIR}/flac-src/${f}.c PROPERTIES
    COMPILE_OPTIONS "-include;${CMAKE_SOURCE_DIR}/src/flac/math.h")
endforeach()
list(APPEND PUX_FLAC_SOURCES ${CMAKE_SOURCE_DIR}/src/flac/math.c)
if(WIN32)  # its fopen and others take UTF-8 names there (share/compat.h)
  list(APPEND PUX_FLAC_SOURCES ${PUX_LIBFLAC_DIR}/src/share/win_utf8_io/win_utf8_io.c)
endif()
add_library(pux_flac STATIC ${PUX_FLAC_SOURCES})
target_compile_definitions(pux_flac PUBLIC FLAC__NO_DLL PRIVATE HAVE_CONFIG_H)
target_include_directories(pux_flac PUBLIC ${PUX_LIBFLAC_DIR}/include
  PRIVATE ${CMAKE_BINARY_DIR}/flac-config ${PUX_LIBFLAC_DIR}/src/libFLAC/include ${CMAKE_SOURCE_DIR}/src
  ${PUX_LIBFLAC_DIR}/src/libFLAC)  # (the renamed copies include deduplication/ from there)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  # No fused multiply-adds: the same floats on every target (as src/cc).
  target_compile_options(pux_flac PRIVATE -w -ffp-contract=off)
elseif(MSVC)
  target_compile_options(pux_flac PRIVATE /w)
endif()
if(NOT WIN32)
  target_link_libraries(pux_flac PUBLIC m)
endif()
