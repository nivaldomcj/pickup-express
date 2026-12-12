// pux-game's runner for one release's game code (ROADMAP 10.4.4): included by
// run_ptbr.cpp (src/game, namespace pux::game), by run_pue1.cpp (PUX_PUE1:
// src/pue1/game, pux::pue1::game, built with src/pue1 first on the include
// path) and by run_pue2.cpp (PUX_PUE2: src/pue2/game, pux::pue2::game; 10.5.4).
// PUX_RUN names the entry; main.cpp picks one by the folder's pux-exe.dat or exe.
//
// pux-game [<game folder>] [-driver gtgl] [other Pickup.exe options]
//
// The game itself, natively: the ported Pickup.exe (src/game) on SDL3 and the
// OpenGL renderer device (src/render/gtgl). <game folder> is the player's copy
// of the game (an installed copy or the disc tree): its assets, and the
// strings and tables of its exe (src/game/exe.h): pux-exe.dat, which
// pux-install writes from the player's exe (10.6), or the exe itself.
// Without one, the folder "game" beside the program (in a macOS app bundle,
// Contents/Resources/game), where the install script puts it (8.2).
// Milestone 4: silent and single-player (docs/project/stack-research.md).
//
// This file only provides what Windows provided: the window, the events (as
// window messages and DirectInput input), the clock and the settings folder;
// the game's own WinMain (0x42c940, game_main) runs the rest.
//
// Debugging aids (environment), for runs without a person at the keyboard:
//   PUX_SCRIPT=<file>  timed key events, one per line: "<frame> tap|down|up
//                      <DIK hex>" or "<frame> quit" ('#' starts a comment), as
//                      tools/xp/scripts/*.txt for pxrec; frames are the frames
//                      the renderer presents (1, 2, ...), a tap is down then up
//                      2 frames later; quit closes the window. "<frame> type
//                      <word>" types the word as a person would: per character
//                      (one every 4 frames) the key's tap and its WM_CHAR (the
//                      passwords, the name entry); Backspace, Tab, Enter and
//                      Esc downs also give their WM_CHAR, as a keyboard does.
//                      While a script runs the window counts as focused
//                      whatever the desktop does; "<frame> blur <ms>" loses
//                      the focus as the window's own event does and gives it
//                      back <ms> milliseconds later (wall clock: the game
//                      presents no frames without the focus; 10.9).
//                      "<frame> crash" writes through a null pointer
//                      there (the crash log's checks, 10.10); "<frame> crash
//                      fail" stops on a fatal error of the native layer.
//   PUX_WINDOWED=1     the original's -windowed (for a launch without options)
//   PUX_HIDDEN=1       the window is created hidden and never shown, raised,
//                      made fullscreen or moved (the game's own fullscreen
//                      setting is ignored); rendering and PUX_SHOT still work.
//                      The program is a background app (no Dock icon, never
//                      the active app) and ignores the real keyboard, mouse
//                      and gamepads: only the script drives it.
//   PUX_SOUND=0|1      the game's sound (the emulated DirectSound, played
//                      through SDL audio): on by default, off with PUX_HIDDEN
//                      (scripted runs stay silent and keep the silent game's
//                      timing: docs/game/sound.md). Off: "Sound - Off".
//   PUX_MUSIC=<folder>  the CD music's track files (TrackNN.wav, .flac or .ogg,
//                      written by pux-install from the player's image); default
//                      <game folder>/Music. Played with the sound (PUX_SOUND);
//                      without them the game has no CD music, as without a CD drive.
//   PUX_CDLOG=1        each MCI call of the CD music on stderr, with its result
//                      and the time it took (src/game/cd_emulation.cpp).
//   PUX_SOUND_WAV=<path>  the mix also written there (16-bit stereo WAV at
//                      44,100 Hz); with SDL_AUDIO_DRIVER=dummy a silent check.
//                      Keep such recordings out of the repository.
//   PUX_SHOT=<frame>:<path>[,...]  that presented frame saved as a binary PPM
//                      at the game's resolution (GtDevice::ReadScreen). Keep
//                      such pictures out of the repository (captures/ or a
//                      scratch folder).
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "cc/release.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/game.h"
#include "game/sys.h"
#include "cc/native/platform.h"
#include "formats/exe_data.h"
#include "formats/exe_icon.h"
#include "formats/files.h"
#include "crash/crash.h"
#include "render/gtgl.h"
#include "version/version.h"
#if defined(__EMSCRIPTEN__)
#include "web/music.h"
#include "web/yield.h"
#endif

namespace {

#ifdef PUX_PUE1
using namespace pux::pue1::game;
#elif defined(PUX_PUE2)
using namespace pux::pue2::game;
#else
using namespace pux::game;
#endif

SDL_Window* g_window = nullptr;
bool g_hidden = false;  // PUX_HIDDEN

// ---- PUX_SOUND: the emulated DirectSound's mix, pulled by SDL's audio thread ----
SDL_AudioStream* g_audio = nullptr;
std::FILE* g_wav = nullptr;  // PUX_SOUND_WAV
unsigned g_wav_bytes = 0;
void wav_header(unsigned bytes) {
    auto u32le = [](unsigned v) { std::fputc(int(v & 0xff), g_wav), std::fputc(int((v >> 8) & 0xff), g_wav),
                                  std::fputc(int((v >> 16) & 0xff), g_wav), std::fputc(int(v >> 24), g_wav); };
    auto u16le = [](unsigned v) { std::fputc(int(v & 0xff), g_wav), std::fputc(int((v >> 8) & 0xff), g_wav); };
    std::fseek(g_wav, 0, SEEK_SET);
    std::fputs("RIFF", g_wav), u32le(36 + bytes), std::fputs("WAVEfmt ", g_wav), u32le(16);
    u16le(1), u16le(2), u32le(44100), u32le(44100 * 4), u16le(4), u16le(16);
    std::fputs("data", g_wav), u32le(bytes);
}
void SDLCALL audio_pull(void*, SDL_AudioStream* stream, int additional, int) {
    static std::vector<float> buf;
    static std::vector<int16_t> pcm;
    const int frames = additional / int(2 * sizeof(float));
    if (frames <= 0) return;
    buf.resize(size_t(frames) * 2);
    sys::sound_mix(buf.data(), frames);
    SDL_PutAudioStreamData(stream, buf.data(), frames * int(2 * sizeof(float)));
    if (g_wav) {
        pcm.resize(buf.size());
        for (size_t i = 0; i < buf.size(); ++i) pcm[i] = int16_t(std::lround(buf[i] * 32767.0f));
        g_wav_bytes += unsigned(std::fwrite(pcm.data(), 2, pcm.size(), g_wav) * 2);
    }
}
void open_audio() {
    constexpr int kRate = 44100;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "sound: %s\n", SDL_GetError());
        return;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
    g_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audio_pull, nullptr);
    if (!g_audio) {
        std::fprintf(stderr, "sound: %s\n", SDL_GetError());
        return;
    }
    if (const char* p = std::getenv("PUX_SOUND_WAV"); p && (g_wav = std::fopen(p, "wb"))) wav_header(0);
    sys::sound_open(kRate);
    SDL_ResumeAudioStreamDevice(g_audio);
}

// ---- PUX_SCRIPT / PUX_SHOT ----
struct ScriptEvent {
    unsigned frame;
    int kind;  // 0 down, 1 up, 2 quit, 3 WM_CHAR (dik holds the character), 4 win, 5 blur (dik: its milliseconds),
               // 6 crash (dik: 0 a bad write, 1 a fatal error)
    u32 dik;
};

// The HID usage (SDL scancode) of a character typed on a US keyboard: letters,
// digits, space; 0 for anything else.
u32 hid_from_char(char c) {
    if (c >= 'a' && c <= 'z') return 4u + u32(c - 'a');
    if (c >= 'A' && c <= 'Z') return 4u + u32(c - 'A');
    if (c >= '1' && c <= '9') return 30u + u32(c - '1');
    if (c == '0') return 39;
    if (c == ' ') return 44;
    return 0;
}
std::vector<ScriptEvent> g_script;  // sorted by frame
size_t g_script_next = 0;
std::vector<std::pair<unsigned, std::string>> g_shots;

bool load_script(const char* path) {
    std::FILE* f = std::fopen(path, "r");
    if (!f) return false;
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        if (char* c = std::strchr(line, '#')) *c = 0;
        unsigned frame = 0, dik = 0;
        char cmd[16] = {};
        if (char word[64] = {}; std::sscanf(line, "%u %15s %63s", &frame, cmd, word) == 3 && !std::strcmp(cmd, "type")) {
            for (unsigned i = 0; word[i]; ++i) {
                const unsigned at = frame + 4 * i;
                const u32 key = sys::dik_from_hid(hid_from_char(word[i]));
                if (key) g_script.push_back({at, 0, key});
                g_script.push_back({at, 3, u32(u8(word[i]))});  // after the key down, as TranslateMessage
                if (key) g_script.push_back({at + 2, 1, key});
            }
            continue;
        }
        const int n = std::sscanf(line, "%u %15s %x", &frame, cmd, &dik);
        if (n >= 2 && !std::strcmp(cmd, "quit")) g_script.push_back({frame, 2, 0});
        if (n >= 2 && !std::strcmp(cmd, "win")) g_script.push_back({frame, 4, 0});
        if (n >= 2 && !std::strcmp(cmd, "crash")) {
            char how[16] = "";
            std::sscanf(line, "%*u %*s %15s", how);
            g_script.push_back({frame, 6, u32(!std::strcmp(how, "fail"))});
            continue;
        }
        if (unsigned ms = 0; std::sscanf(line, "%u %15s %u", &frame, cmd, &ms) == 3 && !std::strcmp(cmd, "blur")) {
            g_script.push_back({frame, 5, ms});
            continue;
        }
        if (n < 3) continue;
        if (!std::strcmp(cmd, "down") || !std::strcmp(cmd, "tap")) {
            g_script.push_back({frame, 0, dik});
            // The control characters a key down also gives (WM_CHAR, as TranslateMessage):
            // Backspace, Tab, Enter (and the keypad's), Esc.
            const u32 c = dik == 0x0e ? 8 : dik == 0x0f ? 9 : dik == 0x1c || dik == 0x9c ? 13 : dik == 0x01 ? 27 : 0;
            if (c) g_script.push_back({frame, 3, c});
        }
        if (!std::strcmp(cmd, "up")) g_script.push_back({frame, 1, dik});
        if (!std::strcmp(cmd, "tap")) g_script.push_back({frame + 2, 1, dik});
    }
    std::fclose(f);
    std::stable_sort(g_script.begin(), g_script.end(), [](const ScriptEvent& a, const ScriptEvent& b) { return a.frame < b.frame; });
    return true;
}

void parse_shots(const char* list) {
    std::string s(list);
    for (size_t i = 0; i < s.size();) {
        size_t j = s.find(',', i);
        if (j == std::string::npos) j = s.size();
        const std::string item = s.substr(i, j - i);
        if (const size_t k = item.find(':'); k != std::string::npos)
            g_shots.emplace_back(unsigned(std::strtoul(item.c_str(), nullptr, 10)), item.substr(k + 1));
        i = j + 1;
    }
}

void save_shot(GtDevice* d, const std::string& path) {
    void* m = ::operator new(sizeof(GtImage));  // in src/cc's arena, as the game's images
    GtImage* img = new (m) GtImage();
    if (d->ReadScreen(img)) {
        const int w = img->GetWidth(0), h = img->GetHeight(0), pitch = img->GetPitch(0);
        const auto* px = static_cast<const u8*>(img->GetImagePtr(0));
        if (std::FILE* f = std::fopen(path.c_str(), "wb")) {
            std::fprintf(f, "P6\n%d %d\n255\n", w, h);
            std::vector<u8> row(size_t(w) * 3);
            for (int y = 0; y < h; ++y) {
                const u8* s = px + size_t(y) * size_t(pitch);
                for (int x = 0; x < w; ++x) row[size_t(x) * 3] = s[x * 4 + 2], row[size_t(x) * 3 + 1] = s[x * 4 + 1], row[size_t(x) * 3 + 2] = s[x * 4];
                std::fwrite(row.data(), 1, row.size(), f);
            }
            std::fclose(f);
            std::fprintf(stderr, "pux-game: frame saved to %s (%dx%d)\n", path.c_str(), w, h);
        }
    }
    img->~GtImage();
    ::operator delete(m);
}

void on_present(GtDevice* d, unsigned frame);
void* g_wnd = nullptr;  // the game's window handle (arena memory)
std::string g_settings_dir;

// Windows messages the game's window procedure (0x42c8f0) and message
// handler (0x414090) read.
constexpr u32 kWmClose = 0x0010, kWmActivate = 0x0006, kWmActivateApp = 0x001c, kWmChar = 0x0102;

// WM_CHAR for a UTF-8 text-input event: each character as the ANSI code page
// (Windows-1252, here Latin-1) code TranslateMessage would give; others dropped.
void post_chars(const char* utf8) {
    for (const auto* p = reinterpret_cast<const u8*>(utf8); *p;) {
        u32 c = *p++;
        if (c >= 0xc0 && c < 0xe0 && (*p & 0xc0) == 0x80) c = ((c & 0x1f) << 6) | (*p++ & 0x3f);
        else if (c >= 0x80) {  // a longer sequence or a stray byte: skipped
            while ((*p & 0xc0) == 0x80) ++p;
            continue;
        }
        if (c < 0x100) sys::post_message(g_wnd, kWmChar, c, 0);
    }
}

// The window's icon: Pickup.exe's own (src/formats/exe_icon.h), from the
// pux-icon.ico pux-install wrote from it (the images byte for byte), or from the
// folder's exe (a disc tree), the largest image with the others as alternates.
// The Windows taskbar, the macOS Dock and X11 show it; GNOME on Wayland takes a
// desktop entry's (install.sh's, from pux-install's pux-icon.png).
void set_icon() {
#if defined(__EMSCRIPTEN__)
    return;  // a browser's canvas has no icon (and the web build catches no exceptions, 10.7.2)
#endif
    std::vector<pux::IconImage> icons;
    try {
        const std::filesystem::path dir = crt::game_dir;
        if (std::filesystem::is_regular_file(dir / "pux-icon.ico")) icons = pux::ico_icons(pux::read_file(dir / "pux-icon.ico"));
        if (icons.empty()) icons = pux::exe_icons(pux::read_file(pux::exe_data::exe_in(dir)));
    } catch (const std::exception&) {
        return;
    }
    SDL_Surface* first = nullptr;
    for (const pux::IconImage& im : icons) {
        SDL_Surface* s = SDL_CreateSurface(im.w, im.h, SDL_PIXELFORMAT_RGBA32);
        if (!s) continue;
        for (int y = 0; y < im.h; ++y)
            std::memcpy(static_cast<u8*>(s->pixels) + size_t(y) * size_t(s->pitch), &im.rgba[size_t(y) * size_t(im.w) * 4], size_t(im.w) * 4);
        if (!first) {
            first = s;
            continue;
        }
        SDL_AddSurfaceAlternateImage(first, s);
        SDL_DestroySurface(s);
    }
    if (!first) return;
    SDL_SetWindowIcon(g_window, first);
    SDL_DestroySurface(first);
}

void* create_window(const char* title, int w, int h) {
    pux::render::gl_window_attributes();
    g_window = SDL_CreateWindow(title, w, h, SDL_WINDOW_OPENGL | (g_hidden ? SDL_WINDOW_HIDDEN : 0));
    if (!g_window) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return nullptr;
    }
    if (!g_hidden) set_icon();
    pux::render::register_gl_device(g_window);
    g_wnd = sys::arena_handle();
    // The window starts active, as a newly shown Windows window does.
    sys::post_message(g_wnd, kWmActivateApp, 1, 0);
    sys::post_message(g_wnd, kWmActivate, 1, 0);
    sys::input_focus(true);
    // WM_CHAR: the passwords and the name entry (a hidden run takes its
    // characters from the script only, and leaves the desktop's input alone).
    if (!g_hidden) SDL_StartTextInput(g_window);
    return g_wnd;
}

void set_window_text(void*, const char* text) {
    if (g_window) SDL_SetWindowTitle(g_window, text);
}
void show_window(void*, int cmd) {
    if (!g_window || g_hidden) return;
    if (cmd) SDL_ShowWindow(g_window), SDL_RaiseWindow(g_window);
    else SDL_HideWindow(g_window);
}
void destroy_window(void*) {
    if (g_window) SDL_DestroyWindow(g_window);
    g_window = nullptr;
}

// The pointer, while the game holds its exclusive mouse with the focus (the
// original's DISCL_EXCLUSIVE DirectInput mouse, for which Windows hides the
// pointer and gives the game the mouse):
// - fullscreen, taken: the mouse is the game's, its motion with no screen edge.
//   SDL's relative mode, except on X11: there it grabs the pointer, and GNOME's
//   overview and Alt+Tab cannot open while another program holds a grab
//   (8.3.4). On X11 the pointer is hidden and brought back to the window's
//   centre when it strays (motion events); SDL reports no motion for its warps.
// - windowed, hidden: only hidden while it is over the window, free to leave it
//   (the user, 2026-12-05: a held pointer in a window gets in the way). SDL
//   hides it over its window alone on every system (macOS: a cursor rectangle
//   on the window's view; Windows: the client area; X11 and Wayland: the
//   window's cursor). The game gets the motion while the pointer is over it.
enum class Pointer { shown, hidden, taken };
bool g_x11 = false;
Pointer g_pointer = Pointer::shown;
void set_pointer(Pointer p) {
    if (p == g_pointer) return;
    if (g_pointer == Pointer::taken && !g_x11) SDL_SetWindowRelativeMouseMode(g_window, false);
    else if (g_pointer != Pointer::shown) SDL_ShowCursor();
    g_pointer = p;
    if (p == Pointer::hidden) {
        SDL_HideCursor();
    } else if (p == Pointer::taken && !g_x11) {
        SDL_SetWindowRelativeMouseMode(g_window, true);
    } else if (p == Pointer::taken) {
        int w = 0, h = 0;
        SDL_GetWindowSize(g_window, &w, &h);
        SDL_WarpMouseInWindow(g_window, float(w) / 2, float(h) / 2);
        SDL_HideCursor();
    }
}
void recentre_pointer(float x, float y) {
    if (!g_x11 || g_pointer != Pointer::taken) return;
    int w = 0, h = 0;
    SDL_GetWindowSize(g_window, &w, &h);
    if (std::fabs(x - float(w) / 2) > float(w) / 4 || std::fabs(y - float(h) / 2) > float(h) / 4)
        SDL_WarpMouseInWindow(g_window, float(w) / 2, float(h) / 2);
}

// The crash log (10.10, src/crash): its header, and the message after the report.
#if defined(__x86_64__) || defined(_M_X64)
constexpr const char* kArch = "x86-64";
#elif defined(__aarch64__) || defined(_M_ARM64)
constexpr const char* kArch = "arm64";
#elif defined(__wasm__)
constexpr const char* kArch = "WebAssembly";
#else
constexpr const char* kArch = "another processor";
#endif
void crash_box(const char* path) {
    if (g_hidden) return;
    // The window out of the way first: a fullscreen game would cover the box.
    if (g_window) SDL_HideWindow(g_window);
    char text[1400];
    std::snprintf(text, sizeof text, "PickUp Express stopped: it crashed.\n\nA report was written to\n%s\n\n(build %s)", path,
                  pux::version());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PickUp Express", text, nullptr);
}
void install_crash_log(const char* release) {
    char header[600];
    const void* base = nullptr;
#if __SIZEOF_POINTER__ == 8
    base = pux::cc::arena::g_base;
#endif
    const int v = SDL_GetVersion();
    std::snprintf(header, sizeof header,
                  "PickUp Express %s crash report\nrelease: %s\nsystem: %s, %s, SDL %d.%d.%d\nthe arena (the game's 32-bit pointers) at %#llx\n",
                  pux::version(), release, SDL_GetPlatform(), kArch, SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
                  SDL_VERSIONNUM_MICRO(v), static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(base)));
    pux::crash::install((g_settings_dir + "/crashes").c_str(), header, crash_box);
    sys::log_hook = pux::crash::line;
    pux::cc::native::set_fail_hook(pux::crash::note);
}

// The window lost or got the focus (its events, or a script's blur).
Uint64 g_refocus_at = 0;  // a script's blur: when the focus comes back (SDL ticks), 0 none
void set_focus(bool in) {
    sys::input_focus(in);
    sys::sound_focus(in);  // the effects muted without the focus, the music on (10.9)
    sys::post_message(g_wnd, kWmActivateApp, in, 0);
    sys::post_message(g_wnd, kWmActivate, in, 0);
}

void events() {
#if defined(__EMSCRIPTEN__)
    pux::web::yield_if_due();  // a loop that polls without presenting (10.7.2)
#endif
    if (g_refocus_at && SDL_GetTicks() >= g_refocus_at) {
        if (std::getenv("PUX_SCRIPT_LOG")) std::fprintf(stderr, "pux-game: the focus back\n");
        g_refocus_at = 0, set_focus(true);
    }
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (g_hidden && e.type >= SDL_EVENT_KEY_DOWN && e.type < SDL_EVENT_FINGER_DOWN) continue;  // keys, text, mouse, joysticks, gamepads
        switch (e.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            sys::post_message(g_wnd, kWmClose, 0, 0);
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (!g_script.empty() || g_hidden) break;  // a scripted or hidden run: always focused
            set_focus(e.type == SDL_EVENT_WINDOW_FOCUS_GAINED);
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!e.key.repeat)
                if (const u32 dik = sys::dik_from_hid(u32(e.key.scancode))) sys::input_key(dik, e.type == SDL_EVENT_KEY_DOWN);
            // The control characters TranslateMessage makes WM_CHAR of (text
            // input gives only printable ones); with auto-repeat, as Windows.
            if (e.type == SDL_EVENT_KEY_DOWN) {
                const u32 c = e.key.key == SDLK_BACKSPACE ? 8 : e.key.key == SDLK_TAB ? 9 : e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER ? 13 : e.key.key == SDLK_ESCAPE ? 27 : 0;
                if (c) sys::post_message(g_wnd, kWmChar, c, 0);
            }
            break;
        case SDL_EVENT_TEXT_INPUT:
            post_chars(e.text.text);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            sys::input_mouse_motion(int32_t(e.motion.xrel), int32_t(e.motion.yrel));
            recentre_pointer(e.motion.x, e.motion.y);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            sys::input_mouse_wheel(int32_t(e.wheel.y * 120));
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            const u32 b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : e.button.button == SDL_BUTTON_MIDDLE ? 2 : 3;
            sys::input_mouse_button(b, e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            break;
        }
        case SDL_EVENT_GAMEPAD_ADDED:
            SDL_OpenGamepad(e.gdevice.which), sys::input_joystick(true);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            sys::input_joystick(false);
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if (e.gaxis.axis < 6) sys::input_joystick_axis(e.gaxis.axis, e.gaxis.value);
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            sys::input_joystick_button(e.gbutton.button, e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
            break;
        default:
            break;
        }
    }
    if (g_window && !g_hidden) {
        const SDL_WindowFlags f = SDL_GetWindowFlags(g_window);
        set_pointer(!sys::mouse_exclusive() || !(f & SDL_WINDOW_INPUT_FOCUS) ? Pointer::shown
                    : f & SDL_WINDOW_FULLSCREEN                             ? Pointer::taken
                                                                            : Pointer::hidden);
    }
}

// The script's `<frame> win`: a test aid of this runner, not of the game. In a
// race (state +0x294 = 3) it hands the game a won position and lets the game's own
// code end the race, so the end screens can be reached by a script that
// cannot drive:
//   Delivery Express (mode 1, single races and championships): the local
//     player's points (+0x48) above everyone's, the clock (+0x1110) at 1 s;
//     the mode's frame (0x405bd0) ends the race. Its leave (0x405ac0) ranks
//     the places by fuel efficiency (+0x54 = 10,000 - 10,000 / rate x fuel
//     burnt +0x112c / distance +0x1130), so the player's car's fuel burnt is
//     held at 0 until the race ends (hold_win, each frame): 10,000, the best.
//     (Corrected 2026-12-02: before, a standing car won only while its
//     odometer stayed 0.)
//   Formula Express (mode 2): the local player's laps (+0x5c) = the race's
//     (+0x1178); the mode's frame (0x407610) marks the player finished with
//     the clock, then the end phases and the results run.
// Anything else (another mode, not racing) is left alone, with a note; in
// Delivery Express a `win` with 1 s or less left does nothing, so scripts may
// repeat it without knowing when each race starts.
// The game object's local player (PT-BR +0x12dc; PUE1's tail is 0xc earlier,
// +0x12d0: pxrec's release table) and its next-player walk.
#ifdef PUX_PUE1
constexpr unsigned kMe = 0x12d0, kState = 0x294, kMode = 0x2a0, kClock = 0x1110, kLaps = 0x1178;
u8* next_player(Game* g, u8* p) { return game_next_player_0x41c110(g, p); }
#elif defined(PUX_PUE2)
// PUE2's game object moves nearly every field from +0x58 on (tools/re/releases.py):
// the local player +0x12c4, the state +0x288, the mode +0x294, the clock +0x1108,
// the laps +0x1170.
constexpr unsigned kMe = 0x12c4, kState = 0x288, kMode = 0x294, kClock = 0x1108, kLaps = 0x1170;
u8* next_player(Game* g, u8* p) { return game_next_player_0x41be00(g, p); }
#else
constexpr unsigned kMe = 0x12dc, kState = 0x294, kMode = 0x2a0, kClock = 0x1110, kLaps = 0x1178;
u8* next_player(Game* g, u8* p) { return game_next_player_0x41c830(g, p); }
#endif
u8* g_win_car;  // the car whose fuel burnt is held at 0, or null
void hold_win() {
    if (!g_win_car) return;
    Game* g = pux::cc::ptr_from_bits<Game>(exe::ref<u32>(startup::kGlobalGame));
    u8* me = g ? ptr<u8>(g, kMe) : nullptr;
    if (!me || at<u32>(g, kState) != 3 || at<u32>(g, kMode) != 1 || at<i64>(g, kClock) > 100000) {
        g_win_car = nullptr;  // the race is over (a new one starts with more than 1 s)
        return;
    }
    if (ptr<u8>(me, 0x44) == g_win_car) at<float>(g_win_car, 0x112c) = 0.0f;
}
void script_win() {
    Game* g = pux::cc::ptr_from_bits<Game>(exe::ref<u32>(startup::kGlobalGame));  // the exe's global
    u8* me = g ? ptr<u8>(g, kMe) : nullptr;
    if (!me || at<u32>(g, kState) != 3) {
        std::fprintf(stderr, "pux-game: win: not in a race\n");
        return;
    }
    switch (at<u32>(g, kMode)) {
    case 1: {
        if (at<i64>(g, kClock) <= 100000) return;  // already ending: a repeated `win` changes nothing
        int32_t best = 0;
        for (u8* p = next_player(g, nullptr); p; p = next_player(g, p))
            if (p != me && at<int32_t>(p, 0x48) > best) best = at<int32_t>(p, 0x48);
        at<int32_t>(me, 0x48) = best + 1000;
        at<i64>(g, kClock) = 100000;
        g_win_car = ptr<u8>(me, 0x44);
        if (g_win_car) at<float>(g_win_car, 0x112c) = 0.0f;
        std::fprintf(stderr, "pux-game: win: Delivery Express, %d points, 1 s left\n", best + 1000);
        return;
    }
    case 2:
        at<int32_t>(me, 0x5c) = at<int32_t>(g, kLaps);
        std::fprintf(stderr, "pux-game: win: Formula Express, %d laps\n", at<int32_t>(g, kLaps));
        return;
    default:
        std::fprintf(stderr, "pux-game: win: mode %u not handled\n", at<u32>(g, kMode));
        return;
    }
}

// After each presented frame: the screenshots of that frame, then the
// script's events due (seen by the game's next input poll).
// The script's `<frame> crash [fail]`: a crash on the game's stack, as a bug in
// the game code would make one, for the crash log's checks (10.10): a write
// through a null pointer, or with `fail` a fatal error of the native layer.
#if defined(__clang__)
__attribute__((noinline))
#endif
void script_crash(u32 how) {
    if (how == 1) pux::cc::native::fail("the script's crash: a fatal error (PUX_SCRIPT)");
#if defined(__EMSCRIPTEN__)
    __builtin_trap();  // address 0 is memory like any other in WebAssembly: a trap instead
#else
    volatile int* volatile p = nullptr;
    *p = 1;
#endif
}

void on_present(GtDevice* d, unsigned frame) {
    hold_win();
    for (const auto& s : g_shots)
        if (s.first == frame) save_shot(d, s.second);
    for (; g_script_next < g_script.size() && g_script[g_script_next].frame <= frame; ++g_script_next) {
        const ScriptEvent& e = g_script[g_script_next];
        if (std::getenv("PUX_SCRIPT_LOG")) std::fprintf(stderr, "pux-game: frame %u: %s %02x\n", frame, e.kind == 0 ? "down" : e.kind == 1 ? "up" : e.kind == 3 ? "char" : e.kind == 4 ? "win" : e.kind == 5 ? "blur" : e.kind == 6 ? "crash" : "quit", e.dik);
        if (e.kind == 2)
            sys::post_message(g_wnd, kWmClose, 0, 0);
        else if (e.kind == 3)
            sys::post_message(g_wnd, kWmChar, e.dik, 0);
        else if (e.kind == 4)
            script_win();
        else if (e.kind == 5)
            set_focus(false), g_refocus_at = SDL_GetTicks() + e.dik;
        else if (e.kind == 6)
            script_crash(e.dik);
        else
            sys::input_key(e.dik, e.kind == 0);
    }
}

// SHGetFolderPathA(CSIDL_LOCAL_APPDATA): where PickupExpress.cfg lives.
bool folder_path(int32_t, char* out) {
    std::snprintf(out, 260, "%s", g_settings_dir.c_str());
    return true;
}

void qpc(i64* v) { *v = i64(SDL_GetPerformanceCounter()); }
void qpf(i64* v) { *v = i64(SDL_GetPerformanceFrequency()); }
u32 ticks() { return u32(SDL_GetTicks()); }

}  // namespace

#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall AttachConsole(unsigned long process);
extern "C" __declspec(dllimport) void* __stdcall GetStdHandle(unsigned long which);
#endif

int PUX_RUN(int argc, char** argv) {
    // The name the desktop shows for the window and the sound stream; the id
    // is the macOS bundle's and the Linux desktop entries' StartupWMClass
    // (Wayland's app id, X11's WM_CLASS).
    SDL_SetAppMetadata("PickUp Express", nullptr, "pux.pickupexpress");
#if defined(_WIN32)
    // Started from a console: the logs go there (a GUI program has none of its
    // own). Not when the output goes somewhere already (redirected, Wine).
    const void* out = GetStdHandle(0xfffffff5u);  // STD_OUTPUT_HANDLE
    if ((!out || out == reinterpret_cast<void*>(-1)) && AttachConsole(0xffffffffu)) {  // ATTACH_PARENT_PROCESS
        std::freopen("CONOUT$", "w", stdout);
        std::freopen("CONOUT$", "w", stderr);
    }
#endif
    // The build first (docs/project/versioning.md), so a log names the build it came from.
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("PickUp Express %s\n", pux::version());
        return 0;
    }
    std::fprintf(stderr, "PickUp Express %s\n", pux::version());
    // The game folder: the first argument, else "game" beside the program.
    int first_option = 2;
    static std::string dir;
    if (argc >= 2 && argv[1][0] != '-') {
        dir = argv[1];
    } else {
        first_option = 1;
        const char* base = SDL_GetBasePath();
        dir = std::string(base ? base : "./") + "game";
    }
#ifdef PUX_PUE1
    const char* kRelease = "PUE1, the Swedish release (PickUp.exe)";
#elif defined(PUX_PUE2)
    const char* kRelease = "PUE2, the English/Swedish release (Pickup2.exe)";
#else
    const char* kRelease = "the PT-BR release (Pickup.exe)";
#endif
    if (!exe::load(dir.c_str())) {
        // PUX_HINT: what a launcher tells the player instead (the AppImage: how to make the folder).
        const char* hint = std::getenv("PUX_HINT");
        const std::string text = pux::exe_data::read(dir).path.string() + ": " + exe::why() + ".\n\nThe game reads the strings and tables of " +
                                 kRelease + " from the game folder's pux-exe.dat, which pux-install writes, or from the exe itself.\n\n" +
                                 (hint && *hint ? std::string(hint)
                                                : "usage: pux-game [<game folder>] [Pickup.exe options]; without a folder, \"game\" beside the program");
        std::fprintf(stderr, "%s\n", text.c_str());
        // Also in a box: started from a file manager, nobody sees stderr.
        if (!std::getenv("PUX_HIDDEN")) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PickUp Express", text.c_str(), nullptr);
        return 1;
    }
    crt::game_dir = dir.c_str();
    // src/cc opens the game's files by the original's relative paths, as the
    // game's C runtime does (crt::fopen: under the game folder, '\\' as the
    // separator, names matched as Windows does).
    pux::cc::native::set_open_file([](const char* path, const char* mode) -> void* { return crt::fopen(path, mode); });
#ifdef PUX_PUE1
    pux::cc::g_pue1 = true;  // the engine computes as PUE1's Cc.dll (src/cc/release.h)
#endif
    // The settings file's folder: PUX_SETTINGS_DIR (a test run's own), else the user's.
    const char* pref = std::getenv("PUX_SETTINGS_DIR");
    if (!pref || !*pref) pref = SDL_GetPrefPath("pux", "PickupExpress");
    g_settings_dir = pref ? pref : ".";
    if (!g_settings_dir.empty() && g_settings_dir.back() == '/') g_settings_dir.pop_back();
#ifdef PUX_PUE2
    // PUE2 names its settings file Pickup.cfg in that folder, as PUE1 does (C:\Pickup.cfg,
    // mapped to the user's folder): its own subfolder keeps the two apart (PT-BR's is
    // PickupExpress.cfg). The settings hold the records too.
    g_settings_dir += "/pue2";
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(std::u8string(g_settings_dir.begin(), g_settings_dir.end())), ec);  // SDL gives UTF-8
    }
#endif
    crt::user_dir = g_settings_dir.c_str();  // screenshots too (8.4.1)
#if !defined(__EMSCRIPTEN__)
    install_crash_log(kRelease);  // <settings folder>/crashes/crash-<time>.log
#endif

    if (const char* s = std::getenv("PUX_HIDDEN")) g_hidden = s[0] == '1';
    pux::render::set_hidden(g_hidden);
    if (const char* s = std::getenv("PUX_SCRIPT"); s && !load_script(s)) {
        std::fprintf(stderr, "PUX_SCRIPT: cannot read %s\n", s);
        return 1;
    }
    if (const char* s = std::getenv("PUX_SHOT")) parse_shots(s);
    if (!g_script.empty() || !g_shots.empty()) pux::render::set_present_hook(on_present);

    if (g_hidden) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");  // not activated at launch: the desktop keeps its focus
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (const char* v = SDL_GetCurrentVideoDriver()) g_x11 = std::strcmp(v, "x11") == 0;
    bool sound = !g_hidden;
    if (const char* s = std::getenv("PUX_SOUND")) sound = s[0] == '1';
    if (sound) open_audio();
    if (const char* m = std::getenv("PUX_MUSIC")) sys::cd_folder(m);
    else sys::cd_folder((dir + "/Music").c_str());
#if defined(__EMSCRIPTEN__)
    sys::cd_reader(pux::web::music_track);  // the dropped image's tracks (10.7.5)
#endif
    sys::qpc_hook = qpc;
    sys::qpf_hook = qpf;
    sys::tick_count_hook = ticks;
    sys::create_window_hook = create_window;
    sys::set_window_text_hook = set_window_text;
    sys::show_window_hook = show_window;
    sys::destroy_window_hook = destroy_window;
    sys::events_hook = events;
    sys::folder_path_hook = folder_path;

    // The command line as Pickup.exe would get it; the renderer is ours.
    std::string cmd;
    for (int i = first_option; i < argc; ++i) cmd += std::string(i > first_option ? " " : "") + argv[i];
    if (cmd.find("-driver") == std::string::npos) cmd += std::string(cmd.empty() ? "" : " ") + "-driver gtgl";
    // PUX_WINDOWED=1: the original's -windowed, for a launch that passes no
    // options (a double-clicked macOS app: install.sh puts it in the app's
    // LSEnvironment when asked).
    if (const char* w = std::getenv("PUX_WINDOWED"); w && w[0] == '1' && cmd.find("-windowed") == std::string::npos) cmd += " -windowed";
    static std::string cmdline = cmd;
    // On a stack inside the arena: the original's code keeps pointers to its
    // stack objects (src/cc/native/stack.cpp; 8 MB, a Linux main thread's).
    struct Run {
        const char* cmd;
        int r;
    } run{cmdline.c_str(), 0};
    pux::cc::native::run_on_stack([](void* p) {
        auto* run = static_cast<Run*>(p);
        run->r = game_main(run->cmd, 1);
    }, &run, 8ul << 20);
    const int r = run.r;
    if (g_audio) SDL_DestroyAudioStream(g_audio);  // the audio thread stopped
    if (g_wav) wav_header(g_wav_bytes), std::fclose(g_wav);
    SDL_Quit();
    return r;
}
