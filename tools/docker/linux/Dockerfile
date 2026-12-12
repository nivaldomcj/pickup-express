# The Linux build and run environment of the native programs (milestone 8.1.3):
# clang (the default) and GCC (tools/docker/linux.sh -c gcc, ROADMAP 10.11), CMake, Ninja
# and SDL3 from Debian, plus Xvfb and Mesa's software
# OpenGL (llvmpipe) so pux-game runs without a screen. tools/docker/linux.sh.
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        clang-19 lld-19 libc++-19-dev libc++abi-19-dev g++ cmake ninja-build python3 pkg-config \
        libsdl3-dev xvfb xauth libgl1-mesa-dri libglx-mesa0 libegl-mesa0 ca-certificates git \
    && rm -rf /var/lib/apt/lists/*
ENV CC=clang-19 CXX=clang++-19 LANG=C.UTF-8
