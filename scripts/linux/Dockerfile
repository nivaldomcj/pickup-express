# The Linux packages' build environment (milestones 8.6, 8.10): Ubuntu 22.04
# (glibc 2.35, so the AppImage runs on distributions from 2022 on), clang 19
# from apt.llvm.org, CMake 4.5.1, the development files SDL3 needs to be built
# with X11, Wayland, ALSA, PulseAudio and PipeWire (it loads them at run time),
# and appimagetool 1.9.1 with the type-2 runtime 20251108, each pinned by
# SHA-256; dpkg-deb (Ubuntu's own) and rpmbuild for the deb and the rpm.
# x86_64 (emulated on an arm64 Mac). scripts/linux/build.sh.
FROM --platform=linux/amd64 ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl gnupg python3 file \
        g++-12 ninja-build pkg-config libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev \
        libxtst-dev libxfixes-dev libgl-dev libegl-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libwayland-dev \
        libxkbcommon-dev wayland-protocols libdecor-0-dev libdbus-1-dev libudev-dev libdrm-dev libgbm-dev \
    && curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /usr/share/keyrings/llvm.gpg \
    && echo "deb [signed-by=/usr/share/keyrings/llvm.gpg] http://apt.llvm.org/jammy/ llvm-toolchain-jammy-19 main" > /etc/apt/sources.list.d/llvm.list \
    && apt-get update && apt-get install -y --no-install-recommends clang-19 lld-19 \
    && rm -rf /var/lib/apt/lists/*
RUN cd /tmp \
    && curl -fsSLo cmake.tgz https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-linux-x86_64.tar.gz \
    && echo "83b71181fb62b4fe8f26067a9321448572e7a43bd04ff6c7f54a24c33698f16d  cmake.tgz" | sha256sum -c - \
    && tar -xzf cmake.tgz -C /opt && ln -s /opt/cmake-4.5.1-linux-x86_64/bin/cmake /usr/local/bin/cmake && rm cmake.tgz \
    && curl -fsSLo /opt/appimagetool https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    && echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  /opt/appimagetool" | sha256sum -c - \
    && curl -fsSLo /opt/runtime-x86_64 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    && echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  /opt/runtime-x86_64" | sha256sum -c - \
    && chmod +x /opt/appimagetool \
    && dd if=/dev/zero of=/opt/appimagetool bs=1 count=3 seek=8 conv=notrunc 2>/dev/null \
    && cd /opt && ./appimagetool --appimage-extract >/dev/null && mv squashfs-root appimagetool.d && rm appimagetool
# (an AppImage's "AI" magic at ELF byte 8 stops emulators such as Docker's
# Rosetta from running it: zeroed, and the tool unpacked.)
# rpmbuild, for the rpm (8.10.5); a layer of its own, after the others.
RUN apt-get update && apt-get install -y --no-install-recommends rpm && rm -rf /var/lib/apt/lists/*
ENV CC=clang-19 CXX=clang++-19
