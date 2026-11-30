// pux-game <game folder> [-driver gtgl] [other Pickup.exe options]
//
// The game itself, natively: the ported Pickup.exe (src/game) on SDL3 and the
// OpenGL renderer device (src/render/gtgl). <game folder> is the player's copy
// of the game (the disc tree or an installed copy): its assets, and its
// Pickup.exe as a data file for the strings and tables (src/game/exe.h).
// Milestone 4: silent and single-player (docs/stack-research.md).
//
// This file only provides what Windows provided: the window, the events (as
// window messages and DirectInput input), the clock and the settings folder;
// the game's own WinMain (0x42c940, game_main) runs the rest.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "game/crt.h"
#include "game/exe.h"
#include "game/game.h"
#include "game/sys.h"
#include "render/gtgl.h"

namespace {

using namespace pux::game;

SDL_Window* g_window = nullptr;
void* g_wnd = nullptr;  // the game's window handle (arena memory)
std::string g_settings_dir;

// Windows messages the game's window procedure (0x42c8f0) and message
// handler (0x414090) read.
constexpr u32 kWmClose = 0x0010, kWmActivate = 0x0006, kWmActivateApp = 0x001c;

void* create_window(const char* title, int w, int h) {
    pux::render::gl_window_attributes();
    g_window = SDL_CreateWindow(title, w, h, SDL_WINDOW_OPENGL);
    if (!g_window) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return nullptr;
    }
    pux::render::register_gl_device(g_window);
    g_wnd = sys::arena_handle();
    // The window starts active, as a newly shown Windows window does.
    sys::post_message(g_wnd, kWmActivateApp, 1, 0);
    sys::post_message(g_wnd, kWmActivate, 1, 0);
    sys::input_focus(true);
    return g_wnd;
}

void set_window_text(void*, const char* text) {
    if (g_window) SDL_SetWindowTitle(g_window, text);
}
void show_window(void*, int cmd) {
    if (!g_window) return;
    if (cmd) SDL_ShowWindow(g_window), SDL_RaiseWindow(g_window);
    else SDL_HideWindow(g_window);
}
void destroy_window(void*) {
    if (g_window) SDL_DestroyWindow(g_window);
    g_window = nullptr;
}

void events() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            sys::post_message(g_wnd, kWmClose, 0, 0);
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST: {
            const bool in = e.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
            sys::input_focus(in);
            sys::post_message(g_wnd, kWmActivateApp, in, 0);
            sys::post_message(g_wnd, kWmActivate, in, 0);
            break;
        }
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!e.key.repeat)
                if (const u32 dik = sys::dik_from_hid(u32(e.key.scancode))) sys::input_key(dik, e.type == SDL_EVENT_KEY_DOWN);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            sys::input_mouse_motion(int32_t(e.motion.xrel), int32_t(e.motion.yrel));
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

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <game folder (the disc tree)> [Pickup.exe options, e.g. -driver gtgl]\n", argv[0]);
        return 2;
    }
    static std::string dir = argv[1];
    if (!exe::load((dir + "/Pickup.exe").c_str())) {
        std::fprintf(stderr, "%s/Pickup.exe: missing, or not the PT-BR Pickup.exe (its data sections are read from it)\n", dir.c_str());
        return 1;
    }
    crt::game_dir = dir.c_str();
    const char* pref = SDL_GetPrefPath("pux", "PickupExpress");  // the settings file's folder
    g_settings_dir = pref ? pref : ".";
    if (!g_settings_dir.empty() && g_settings_dir.back() == '/') g_settings_dir.pop_back();

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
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
    for (int i = 2; i < argc; ++i) cmd += std::string(i > 2 ? " " : "") + argv[i];
    if (cmd.find("-driver") == std::string::npos) cmd += std::string(cmd.empty() ? "" : " ") + "-driver gtgl";
    static std::string cmdline = cmd;
    const int r = game_main(cmdline.c_str(), 1);
    SDL_Quit();
    return r;
}
