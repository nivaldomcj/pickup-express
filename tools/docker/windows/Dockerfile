# The Windows x64 build of the native programs (milestone 8.1.5): llvm-mingw
# (clang, lld, libc++, the UCRT and winpthreads) cross-compiling from Linux,
# with CMake and Ninja; SDL3 comes from its pinned source (PUX_BUNDLED_SDL).
# Built files stay in a Docker volume: the Mac's antivirus blocks reading
# Windows binaries on its disk (docs/dev/dev-environment.md). tools/docker/windows.sh.
FROM debian:trixie-slim
ARG LLVM_MINGW=20261202
RUN apt-get update && apt-get install -y --no-install-recommends \
        cmake ninja-build python3 ca-certificates curl xz-utils git \
    && rm -rf /var/lib/apt/lists/* \
    && arch=$(uname -m) \
    && curl -sL "https://github.com/mstorsjo/llvm-mingw/releases/download/$LLVM_MINGW/llvm-mingw-$LLVM_MINGW-ucrt-ubuntu-22.04-$arch.tar.xz" \
       | tar -xJ -C /opt && mv /opt/llvm-mingw-* /opt/llvm-mingw
ENV PATH=/opt/llvm-mingw/bin:$PATH
