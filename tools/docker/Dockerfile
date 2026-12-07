# The Windows build environment for the 32-bit programs (pxgame.dll, our
# Pickup.exe, the pxrec proxy, Cc.dll, gtModern.dll): LLVM's clang-cl,
# lld-link, llvm-dlltool and llvm-mc, plus what the build and upload scripts
# use. Built files stay inside the container (tools/docker/winbuild.sh): the
# Mac's antivirus blocks reading them on the host's disk (docs/port/game-port.md).
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
        clang-19 lld-19 llvm-19 python3 rsync openssh-client bash ca-certificates \
    && rm -rf /var/lib/apt/lists/* \
    && cd /usr/lib/llvm-19/bin && for t in clang-cl lld-link; do [ -e $t ] || ln -s $( [ $t = clang-cl ] && echo clang || echo lld ) $t; done
ENV LLVM=/usr/lib/llvm-19/bin LLD=/usr/lib/llvm-19/bin
