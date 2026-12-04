# Runs the Windows x64 build (tools/docker/windows.sh) under Wine without a
# screen (Xvfb, Mesa's software OpenGL), for checks on the Mac (milestone
# 8.2.5). An amd64 image: on an arm64 Mac, Docker emulates it.
FROM --platform=linux/amd64 debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        wine wine64 xvfb xauth libgl1-mesa-dri libglx-mesa0 ca-certificates \
    && rm -rf /var/lib/apt/lists/*
ENV WINEDEBUG=-all WINEPREFIX=/root/.wine LANG=C.UTF-8
RUN xvfb-run -a wineboot -i >/dev/null 2>&1; wineserver -w; true
