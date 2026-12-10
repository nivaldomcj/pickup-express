# The web build's environment (ROADMAP 10.7.1): Emscripten from its official image,
# pinned by version, plus Ninja and rsync. tools/docker/web.sh.
FROM emscripten/emsdk:7.0.4
RUN apt-get update && apt-get install -y --no-install-recommends ninja-build rsync \
    && rm -rf /var/lib/apt/lists/*
ENV LANG=C.UTF-8
