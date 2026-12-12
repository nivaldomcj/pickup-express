#!/bin/sh
# PickUp Express, from your own copy of the game (macOS and Linux).
#
#   ./install.sh <your copy of the game> <output folder>
#
# Your copy: the CD's folder (the mounted disc) or an installed copy, or a disc
# image: .cue with its .bin (or other files), CloneCD .ccd with its .img, or
# .iso. Only an image with the audio tracks (.cue/.bin, CloneCD) gives the CD
# music, written into the game folder as FLAC (lossless, about 200 MB). The port plays the Brazilian release (Gugu Games, 2002), the Swedish
# PickUp Express (2000) and PickUp Express 2 (English/Swedish, 2001; Swedish unless
# started with -language english, as the original).
#
# The script builds our programs from this repository (CMake, Ninja or Make,
# a C++20 compiler; SDL3 is downloaded and built with them unless the system
# has it, on Linux), then makes the game folder from your copy (pux-install)
# and lays it out in <output folder>:
#   macOS: PickUp Express.app (open it like any app) and pux-relay
#   Linux: PickUpExpress (the game, run it), game/, pux-relay, pickup-express.desktop
# with the licenses (LICENSE, THIRD-PARTY-LICENSES.md: in the app's Resources on macOS).
# The game is our pux-game, installed as PickUpExpress: a name apart from the
# original's Pickup.exe in game/ (Windows: PickUpExpress.exe; decided 2026-12-05).
# Nothing of the game is in this repository; your copy is only read.
#
# PUX_BUILD_DIR: where to build (default: build-release in the repository).
# PUX_MUSIC=flac|wav|none: the CD music as FLAC (the default), as WAV (the disc's
# samples, about 300 MB) or none (pux-install --music=...; PUX_NO_MUSIC=1 is none).
# PUX_UNIVERSAL=1 (macOS): the programs for arm64 and x86_64 in one. build.sh uses
# both for the dmg (8.4).
# docs/port/install.md has the details.
set -eu

usage() { sed -n '4,5p' "$0" | sed 's/^# //' >&2; exit 2; }
[ $# -eq 2 ] || usage
COPY=$1
OUT=$2
ROOT=$(cd "$(dirname "$0")" && pwd)
BUILD=${PUX_BUILD_DIR:-$ROOT/build-release}
OS=$(uname -s)

say() { printf '%s\n' "$*"; }
die() { printf 'install.sh: %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

[ -e "$COPY" ] || die "$COPY: not found"
MUSIC=${PUX_MUSIC:-flac}
[ "${PUX_NO_MUSIC:-}" = 1 ] && MUSIC=none
case "$MUSIC" in flac|wav|none) ;; *) die "PUX_MUSIC=$MUSIC: flac, wav or none" ;; esac
if [ -e "$OUT" ] && [ -n "$(ls -A "$OUT" 2>/dev/null)" ]; then die "$OUT: exists and is not empty"; fi

# ---- the tools ----
missing=""
have cmake || missing="$missing cmake"
if have ninja; then GEN=Ninja; elif have make; then GEN="Unix Makefiles"; else missing="$missing ninja"; fi
case "$OS" in
  Darwin)
    if ! xcode-select -p >/dev/null 2>&1; then missing="$missing xcode"; fi
    if [ -n "$missing" ]; then
      say "Needed first:"
      case "$missing" in *xcode*) say "  Apple's command line tools:  xcode-select --install" ;; esac
      case "$missing" in *cmake*|*ninja*) say "  CMake and Ninja:  brew install cmake ninja   (Homebrew, https://brew.sh), or CMake from https://cmake.org" ;; esac
      exit 1
    fi
    CXX_OPT=""
    ;;
  Linux)
    # GCC when there is one, else clang (ROADMAP 10.11: GCC 13 or later, docs/port/install.md)
    if have g++ && have gcc; then CXX_OPT="-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++";
    elif have clang++ && have clang; then CXX_OPT="-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++";
    else missing="$missing g++"; fi
    if [ -n "$missing" ]; then
      say "Needed first (missing:$missing):"
      say "  Debian, Ubuntu:  sudo apt install cmake ninja-build g++"
      say "  Fedora:          sudo dnf install cmake ninja-build gcc-c++"
      say "  Arch:            sudo pacman -S cmake ninja gcc"
      say "(clang instead of GCC works too)"
      say "and SDL3's development files when your system has them (libsdl3-dev, SDL3-devel, sdl3),"
      say "else the X11/Wayland, ALSA/PulseAudio development files SDL needs to be built here."
      exit 1
    fi
    ;;
  *) die "$OS: not supported by this script (Windows: install.cmd)" ;;
esac

# ---- SDL3: the system's (Linux, when present), else built from its source ----
SDL_OPT="-DPUX_BUNDLED_SDL=ON"
if [ "$OS" = Linux ] && have pkg-config && pkg-config --exists sdl3; then
  SDL_OPT="-DPUX_BUNDLED_SDL=OFF"
  say "SDL3 $(pkg-config --modversion sdl3) from the system"
fi
ARCH_OPT=""
if [ "$OS" = Darwin ]; then ARCH_OPT="-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0"; fi
if [ "$OS" = Darwin ] && [ "${PUX_UNIVERSAL:-}" = 1 ]; then ARCH_OPT="$ARCH_OPT -DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"; fi

# ---- build ----
mkdir -p "$BUILD"
LOG=$BUILD/install.log
say "Building in $BUILD (the first time takes a few minutes: SDL3 too)"
# shellcheck disable=SC2086 # the options split into words on purpose
cmake -S "$ROOT" -B "$BUILD" -G "$GEN" -DCMAKE_BUILD_TYPE=RelWithDebInfo $SDL_OPT $ARCH_OPT $CXX_OPT >"$LOG" 2>&1 \
  || { tail -20 "$LOG" >&2; die "CMake failed (all of it in $LOG)"; }
cmake --build "$BUILD" --target pux-game pux-install pux-relay >>"$LOG" 2>&1 \
  || { grep -E "error|Error" "$LOG" | head -20 >&2; die "the build failed (all of it in $LOG)"; }

# ---- the game folder, then the layout ----
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
case "$OS" in
  Darwin)
    APP="$OUT/PickUp Express.app"
    GAME="$APP/Contents/Resources/game"
    ;;
  Linux)
    GAME="$OUT/game"
    ;;
esac
"$BUILD/pux-install" "--music=$MUSIC" "$COPY" "$GAME" || { rm -rf "${APP:-$GAME}"; die "your copy could not be read (above)"; }

case "$OS" in
  Darwin)
    mkdir -p "$APP/Contents/MacOS"
    cp "$BUILD/pux-game" "$APP/Contents/MacOS/PickUpExpress"
    strip -S "$APP/Contents/MacOS/PickUpExpress" 2>/dev/null || true
    cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>PickUp Express</string>
  <key>CFBundleDisplayName</key><string>PickUp Express</string>
  <key>CFBundleIdentifier</key><string>pux.pickupexpress</string>
  <key>CFBundleExecutable</key><string>PickUpExpress</string>
  <key>CFBundleIconFile</key><string>AppIcon</string>
PLIST_ENV
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleVersion</key><string>PLIST_BUILD</string>
  <key>CFBundleShortVersionString</key><string>PLIST_VERSION</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>LSApplicationCategoryType</key><string>public.app-category.racing-games</string>
</dict>
</plist>
PLIST
    # PUX_WINDOWED=1 ./install.sh ...: the app opens in a window (the original's
    # -windowed; a double-clicked app gets no options, its LSEnvironment does);
    # GTGL_SCALE=<n> with it: the window n times the game's 640 x 480.
    ENVXML=""
    [ "${PUX_WINDOWED:-}" = 1 ] && ENVXML="<key>PUX_WINDOWED</key><string>1</string>"
    case "${GTGL_SCALE:-}" in [1-9]) ENVXML="$ENVXML<key>GTGL_SCALE</key><string>$GTGL_SCALE</string>" ;; esac
    [ -n "$ENVXML" ] && ENVXML="  <key>LSEnvironment</key><dict>$ENVXML</dict>"
    # The version: the tag's numbers (0.1.0), and the build's name after them in
    # Finder's Get Info (0.1.0-14-gabc1234; docs/project/versioning.md).
    NAME=$(cat "$BUILD/version/pux-version.txt")
    VERSION=$(PUX_VERSION=$NAME sh "$ROOT/scripts/version.sh" plain)
    awk -v env="$ENVXML" -v version="$VERSION" -v build="${NAME#v}" '$0 == "PLIST_ENV" { if (env != "") print env; next }
      { sub(/PLIST_VERSION/, version); sub(/PLIST_BUILD/, build); print }' "$APP/Contents/Info.plist" > "$APP/Contents/Info.plist.tmp" \
      && mv "$APP/Contents/Info.plist.tmp" "$APP/Contents/Info.plist"
    # The game's own icon (pux-install's, from the copy's exe) for Finder and the Dock.
    [ -f "$GAME/pux-icon.png" ] && sips -s format icns "$GAME/pux-icon.png" --out "$APP/Contents/Resources/AppIcon.icns" >/dev/null 2>&1 || true
    cp "$ROOT/LICENSE" "$ROOT/THIRD-PARTY-LICENSES.md" "$APP/Contents/Resources/"
    codesign --force --sign - "$APP" >/dev/null 2>&1 || true  # an ad-hoc signature, for Apple silicon
    cp "$BUILD/pux-relay" "$OUT/pux-relay"
    say "Done: open \"$APP\""
    ;;
  Linux)
    cp "$BUILD/pux-game" "$OUT/PickUpExpress"
    cp "$BUILD/pux-relay" "$OUT/pux-relay"
    strip --strip-debug "$OUT/PickUpExpress" "$OUT/pux-relay" 2>/dev/null || true # debug info only: the symbol table stays, for the crash log (10.10)
    cp "$ROOT/LICENSE" "$ROOT/THIRD-PARTY-LICENSES.md" "$OUT/"
    cat > "$OUT/pickup-express.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=PickUp Express
Exec="$OUT/PickUpExpress"
Path=$OUT
Icon=$OUT/game/pux-icon.png
StartupWMClass=pux.pickupexpress
Categories=Game;
Terminal=false
DESKTOP
    say "Done: run $OUT/PickUpExpress"
    say "(a menu entry: copy $OUT/pickup-express.desktop to ~/.local/share/applications)"
    ;;
esac
