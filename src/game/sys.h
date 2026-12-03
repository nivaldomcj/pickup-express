// What the game takes from the system: the performance counter and the debug
// log. In the substitution build through the original's import slots, so the
// pxrec proxy's record/replay patches of those slots keep working; natively
// through replaceable hooks (a live clock, or a recording's values). In the
// standalone Pickup.exe (PUX_STANDALONE, src/pickup) the system's own
// functions, called directly (src/pickup/win32.h).
#pragma once

#include "game/core.h"
#ifdef PUX_STANDALONE
#include "pickup/win32.h"
#endif

namespace pux::game::sys {

#ifdef PUX_SUBST
// Pickup.exe's IAT: QueryPerformanceCounter 0x43d2c0, QueryPerformanceFrequency 0x43d2ac.
inline void qpc(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43d2c0))(v); }
inline void qpf(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43d2ac))(v); }
inline void post_quit(int code) { (**reinterpret_cast<void(__stdcall**)(int)>(0x43d41c))(code); }  // PostQuitMessage
inline void sleep(u32 ms) { (**reinterpret_cast<void(__stdcall**)(u32)>(0x43d2bc))(ms); }  // Sleep
#elif defined(PUX_STANDALONE)
inline void qpc(i64* v) { QueryPerformanceCounter(v); }
inline void qpf(i64* v) { QueryPerformanceFrequency(v); }
inline void post_quit(int code) { PostQuitMessage(code); }
inline void sleep(u32 ms) { Sleep(ms); }
#else
void sleep(u32 ms);
void post_quit(int code);  // the native main loop ends
extern bool quit_posted;
extern int quit_code;
extern void (*qpc_hook)(i64*);
extern void (*qpf_hook)(i64*);
inline void qpc(i64* v) { qpc_hook(v); }
inline void qpf(i64* v) { qpf_hook(v); }
#endif

// 0x4147e0: the game's debug log, printf-like, cdecl (game object, format, ...).
// Not ported yet: the original's in the substitution build; natively stderr
// when PUX_LOG is set.
void log(void* game, const char* fmt, ...);

}  // namespace pux::game::sys

// ---- startup & window (area: startup) ---------------------------------------
// The Windows calls of the game's start-up, window, message pump, settings
// folder, CD mixer and MCI (src/game/startup.h). In the substitution build
// through Pickup.exe's import slots; natively through sys.cpp, whose defaults
// run without a window (no dialog, no messages, a mixer that remembers its
// value) and whose hooks the native program sets:
//   create_window_hook   the game's window (the handle must be arena memory:
//                        the game keeps it as a 32-bit word, +0x2c)
//   set_window_text_hook, show_window_hook, destroy_window_hook
//   events_hook          called by peek_message when the queue is empty: the
//                        program turns its platform's events into
//                        post_message(wnd, WM_*, wparam, lparam)
//   folder_path_hook     SHGetFolderPathA(CSIDL_LOCAL_APPDATA): the folder of
//                        PickupExpress.cfg (default: the current directory)
// Window handles, instances and modules are void* (32-bit words in the game).
#if defined(_WIN32) && !defined(_WIN64)
#define PUX_STDCALL __attribute__((stdcall))
#else
#define PUX_STDCALL
#endif

namespace pux::game::sys {

// MSG (0x1c in the 32-bit builds).
struct Msg {
    void* wnd;
    u32 message, wparam, lparam, time;
    int32_t x, y;
};
constexpr u32 kWmQuit = 0x12;
using WndProc = long(PUX_STDCALL*)(void* wnd, u32 msg, u32 wparam, u32 lparam);
// WNDCLASSEXA (0x30 in the 32-bit builds).
struct WndClassEx {
    u32 size, style;
    WndProc proc;
    int32_t cls_extra, wnd_extra;
    void *instance, *icon, *cursor, *background;
    const char *menu, *class_name;
    void* icon_small;
};
// OSVERSIONINFOA (0x94).
struct OsVersion {
    u32 size, major, minor, build, platform;
    char csd[128];
};
// MIXERCONTROLDETAILS (0x18 in the 32-bit builds) with one unsigned value.
struct MixerDetails {
    u32 size, control, channels, items, item_size;
    u32* value;
};
// SHGetFolderPathA (from GetProcAddress).
using FolderPathFn = long(PUX_STDCALL*)(void* wnd, int32_t csidl, void* token, u32 flags, char* out);

#ifdef PUX_SUBST
template <class F>
inline F import_slot(u32 addr) {  // the function an import slot of Pickup.exe holds
    return *reinterpret_cast<F*>(addr);
}
inline int peek_message(Msg* m) {  // PeekMessageA(m, 0, 0, 0, PM_REMOVE)
    return import_slot<int(__stdcall*)(Msg*, void*, u32, u32, u32)>(0x43d414)(m, nullptr, 0, 0, 1);
}
inline int get_message(Msg* m) { return import_slot<int(__stdcall*)(Msg*, void*, u32, u32)>(0x43d3fc)(m, nullptr, 0, 0); }
inline void translate_message(Msg* m) { import_slot<int(__stdcall*)(Msg*)>(0x43d40c)(m); }
inline void dispatch_message(Msg* m) { import_slot<long(__stdcall*)(Msg*)>(0x43d418)(m); }
inline long def_window_proc(void* w, u32 msg, u32 wp, u32 lp) {
    return import_slot<long(__stdcall*)(void*, u32, u32, u32)>(0x43d3e4)(w, msg, wp, lp);
}
inline void set_window_text(void* w, const char* s) { import_slot<int(__stdcall*)(void*, const char*)>(0x43d410)(w, s); }
inline void* create_dialog(void* inst, u32 id, WndProc proc) {  // CreateDialogParamA(inst, id, 0, proc, 0)
    return import_slot<void*(__stdcall*)(void*, u32, void*, WndProc, u32)>(0x43d404)(inst, id, nullptr, proc, 0);
}
inline void show_window(void* w, int cmd) { import_slot<int(__stdcall*)(void*, int)>(0x43d408)(w, cmd); }
inline void update_window(void* w) { import_slot<int(__stdcall*)(void*)>(0x43d400)(w); }
inline void destroy_window(void* w) { import_slot<int(__stdcall*)(void*)>(0x43d3f8)(w); }
inline int get_version(OsVersion* v) { return import_slot<int(__stdcall*)(OsVersion*)>(0x43d2e8)(v); }
inline u32 get_drive_type(const char* root) { return import_slot<u32(__stdcall*)(const char*)>(0x43d2ec)(root); }
inline void set_env(const char* name, const char* value) {
    import_slot<int(__stdcall*)(const char*, const char*)>(0x43d2f0)(name, value);
}
inline void* load_icon(void* inst, u32 id) { return import_slot<void*(__stdcall*)(void*, u32)>(0x43d3f4)(inst, id); }
inline void* load_cursor(void* inst, u32 id) { return import_slot<void*(__stdcall*)(void*, u32)>(0x43d3f0)(inst, id); }
inline u32 register_class(const WndClassEx* c) { return import_slot<u32(__stdcall*)(const WndClassEx*)>(0x43d3ec)(c); }
inline int unregister_class(const char* name, void* inst) {
    return import_slot<int(__stdcall*)(const char*, void*)>(0x43d3e8)(name, inst);
}
inline int get_system_metrics(int i) { return import_slot<int(__stdcall*)(int)>(0x43d3dc)(i); }
inline void* create_window(u32 ex, const char* cls, const char* title, u32 style, int x, int y, int w, int h, void* parent,
                           void* menu, void* inst, void* param) {
    using Fn = void*(__stdcall*)(u32, const char*, const char*, u32, int, int, int, int, void*, void*, void*, void*);
    return import_slot<Fn>(0x43d3d8)(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
}
inline void* load_library(const char* name) { return import_slot<void*(__stdcall*)(const char*)>(0x43d2c4)(name); }
inline void* get_proc_address(void* lib, const char* name) {
    return import_slot<void*(__stdcall*)(void*, const char*)>(0x43d304)(lib, name);
}
inline void free_library(void* lib) { import_slot<int(__stdcall*)(void*)>(0x43d2e0)(lib); }
inline u32 mixer_set_details(u32 mixer, MixerDetails* d, u32 flags) {  // mixerSetControlDetails
    return import_slot<u32(__stdcall*)(u32, MixerDetails*, u32)>(0x43d434)(mixer, d, flags);
}
inline u32 mixer_get_details(u32 mixer, MixerDetails* d, u32 flags) {  // mixerGetControlDetailsA
    return import_slot<u32(__stdcall*)(u32, MixerDetails*, u32)>(0x43d428)(mixer, d, flags);
}
inline u32 mixer_get_line_info(u32 mixer, void* line, u32 flags) {  // mixerGetLineInfoA (MIXERLINEA)
    return import_slot<u32(__stdcall*)(u32, void*, u32)>(0x43d430)(mixer, line, flags);
}
inline u32 mixer_get_line_controls(u32 mixer, void* controls, u32 flags) {  // mixerGetLineControlsA (MIXERLINECONTROLSA)
    return import_slot<u32(__stdcall*)(u32, void*, u32)>(0x43d42c)(mixer, controls, flags);
}
inline u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) {  // mciSendCommandA
    return import_slot<u32(__stdcall*)(u32, u32, u32, void*)>(0x43d424)(id, msg, flags, params);
}
inline int32_t time() { return import_slot<int32_t(__cdecl*)(void*)>(0x43d39c)(nullptr); }  // msvcrt time(0)
#elif defined(PUX_STANDALONE)
// The real window, messages and dialog. The dialog template (0x65, 0x66) is a
// resource of the original's, loaded from PickupOriginal.exe as a data file
// (src/pickup/win32.h). MCI and the mixer are winmm.dll's, as the original's
// (the CD music: the first CD drive, Windows' CD volume; milestone 6.4).
inline const char* int_resource(u32 id) { return reinterpret_cast<const char*>(static_cast<decltype(sizeof 0)>(id)); }
inline int peek_message(Msg* m) { return PeekMessageA(m, nullptr, 0, 0, 1); }  // PM_REMOVE
inline int get_message(Msg* m) { return GetMessageA(m, nullptr, 0, 0); }
inline void translate_message(Msg* m) { TranslateMessage(m); }
inline void dispatch_message(Msg* m) { DispatchMessageA(m); }
inline long def_window_proc(void* w, u32 msg, u32 wp, u32 lp) { return DefWindowProcA(w, msg, wp, long(lp)); }
inline void set_window_text(void* w, const char* s) { SetWindowTextA(w, s); }
inline void* create_dialog(void* inst, u32 id, WndProc proc) {
    void* res = pux::pickup::g_original_resources ? pux::pickup::g_original_resources : inst;
    return CreateDialogParamA(res, int_resource(id), nullptr, reinterpret_cast<void*>(proc), 0);
}
inline void show_window(void* w, int cmd) { ShowWindow(w, cmd); }
inline void update_window(void* w) { UpdateWindow(w); }
inline void destroy_window(void* w) { DestroyWindow(w); }
inline int get_version(OsVersion* v) { return GetVersionExA(v); }
inline u32 get_drive_type(const char* root) { return GetDriveTypeA(root); }
inline void set_env(const char* name, const char* value) { SetEnvironmentVariableA(name, value); }
inline void* load_icon(void* inst, u32 id) { return LoadIconA(inst, int_resource(id)); }
inline void* load_cursor(void* inst, u32 id) { return LoadCursorA(inst, int_resource(id)); }
inline u32 register_class(const WndClassEx* c) { return RegisterClassExA(c); }
inline int unregister_class(const char* name, void* inst) { return UnregisterClassA(name, inst); }
inline int get_system_metrics(int i) { return GetSystemMetrics(i); }
inline void* create_window(u32 ex, const char* cls, const char* title, u32 style, int x, int y, int w, int h, void* parent,
                           void* menu, void* inst, void* param) {
    return CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
}
inline void* load_library(const char* name) { return LoadLibraryA(name); }
inline void* get_proc_address(void* lib, const char* name) { return GetProcAddress(lib, name); }
inline void free_library(void* lib) { FreeLibrary(lib); }
inline void* mixer_handle(u32 m) { return reinterpret_cast<void*>(static_cast<decltype(sizeof 0)>(m)); }
inline u32 mixer_set_details(u32 m, MixerDetails* d, u32 flags) { return mixerSetControlDetails(mixer_handle(m), d, flags); }
inline u32 mixer_get_details(u32 m, MixerDetails* d, u32 flags) { return mixerGetControlDetailsA(mixer_handle(m), d, flags); }
inline u32 mixer_get_line_info(u32 m, void* line, u32 flags) { return mixerGetLineInfoA(mixer_handle(m), line, flags); }
inline u32 mixer_get_line_controls(u32 m, void* c, u32 flags) { return mixerGetLineControlsA(mixer_handle(m), c, flags); }
inline u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) { return u32(mciSendCommandA(id, msg, flags, params)); }
inline int32_t time() { return int32_t(::time(nullptr)); }  // msvcrt's (32-bit time_t)
// The instance game_main passes to WinMain: our module, as the C runtime's
// entry passes it (src/pickup/entry.cpp).
inline void* arena_handle() { return GetModuleHandleA(nullptr); }
#else
int peek_message(Msg* m);
int get_message(Msg* m);
void translate_message(Msg* m);
void dispatch_message(Msg* m);  // to the window procedure of register_class
long def_window_proc(void* w, u32 msg, u32 wp, u32 lp);
void set_window_text(void* w, const char* s);
void* create_dialog(void* inst, u32 id, WndProc proc);  // none natively: 0
void show_window(void* w, int cmd);
void update_window(void* w);
void destroy_window(void* w);
int get_version(OsVersion* v);  // Windows XP (NT 5.1)
u32 get_drive_type(const char* root);  // DRIVE_FIXED
void set_env(const char* name, const char* value);
void* load_icon(void* inst, u32 id);
void* load_cursor(void* inst, u32 id);
u32 register_class(const WndClassEx* c);
int unregister_class(const char* name, void* inst);
int get_system_metrics(int i);  // 0
void* create_window(u32 ex, const char* cls, const char* title, u32 style, int x, int y, int w, int h, void* parent, void* menu,
                    void* inst, void* param);
void* load_library(const char* name);  // "shfolder.dll" only: SHGetFolderPathA through folder_path_hook
void* get_proc_address(void* lib, const char* name);
void free_library(void* lib);
// MCI's "cdaudio" device and the mixer's CD line, emulated over the music
// folder's track files (sys_cd.cpp; without an output or a folder: no CD device).
u32 mixer_set_details(u32 mixer, MixerDetails* d, u32 flags);
u32 mixer_get_details(u32 mixer, MixerDetails* d, u32 flags);
u32 mixer_get_line_info(u32 mixer, void* line, u32 flags);
u32 mixer_get_line_controls(u32 mixer, void* controls, u32 flags);
u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params);
void cd_folder(const char* path);  // the program's side: the folder of TrackNN.wav
void cd_output(int rate);          // (sound_open's) the output's rate
void cd_mix(float* out, int frames);  // (sound_mix's) the music added, on the audio thread
void cd_poll_notify();             // (peek_message's) MM_MCINOTIFY posted
int32_t time();
// The native program's side.
void post_message(void* wnd, u32 msg, u32 wparam, u32 lparam);
void* arena_handle();  // a fresh handle in the arena (a window, an instance)
extern void* (*create_window_hook)(const char* title, int client_w, int client_h);
extern void (*set_window_text_hook)(void* wnd, const char* text);
extern void (*show_window_hook)(void* wnd, int cmd);
extern void (*destroy_window_hook)(void* wnd);
extern void (*events_hook)();
extern bool (*folder_path_hook)(int32_t csidl, char* out);  // out: 260 bytes
#endif

}  // namespace pux::game::sys
// ---- end of startup & window (area: startup) ---------------------------------

// ---- input (area: platform; src/game/input.h) -------------------------------
// DirectInput and the other Windows calls of the input devices and the input
// handler. In the substitution build through Pickup.exe's import slots
// (DirectInputCreateA 0x43d29c, GetTickCount 0x43d2dc, SetActiveWindow
// 0x43d3e0, GetModuleHandleA 0x43d2d8, CreateDirectoryA 0x43d300), so pxrec's
// record and replay hooks (its DirectInput devices' GetDeviceData, the clock)
// see the same calls as from the original. Natively DirectInput is emulated in
// sys.cpp: COM-shaped objects (a vtable word at +0, stdcall-like methods in
// DirectInput 7's slot order) for the keyboard, the mouse and one joystick,
// whose buffered data and state come from what the native program feeds:
//   input_key(dik, down)            a key, by its DirectInput code (DIK_*;
//                                   dik_from_hid() maps a USB HID usage, which
//                                   is SDL's scancode)
//   input_mouse_motion(dx, dy)      relative motion (mickeys; SDL's relative
//                                   mouse mode: the game's mouse is exclusive)
//   input_mouse_wheel(dz)           120 per notch, as Windows
//   input_mouse_button(n, down)     0 left, 1 right, 2 middle, 3 the fourth
//   input_joystick(attached)        the first joystick plugged in or not
//   input_joystick_axis(i, v)       axis i (0..5: x y z rx ry rz), -32768..32767
//                                   (SDL's range; the device's range, dead zone
//                                   and saturation are applied as DirectInput
//                                   does, to the game's 0..10000)
//   input_joystick_button(n, down)  buttons 0..31
//   input_focus(focused)            the window lost or got the focus: the
//                                   devices are lost (DIERR_INPUTLOST) and
//                                   cannot be acquired until it comes back
// Each buffered record gets tick_count() as its time stamp and a sequence
// number, as DirectInput stamps them. Window handles and instances are void*.
#ifndef PUX_STDCALL
#if defined(_WIN32) && !defined(_WIN64)
#define PUX_STDCALL __attribute__((stdcall))
#else
#define PUX_STDCALL
#endif
#endif

namespace pux::game::sys {

#ifdef PUX_SUBST
// DirectInputCreateA(instance, version, out, 0): the IDirectInputA's word.
inline int32_t di_create(void* inst, u32 version, u32* out) {
    return (**reinterpret_cast<int32_t(__stdcall**)(void*, u32, u32*, void*)>(0x43d29c))(inst, version, out, nullptr);
}
inline u32 tick_count() { return (**reinterpret_cast<u32(__stdcall**)()>(0x43d2dc))(); }
// DirectSoundCreate(0, out, 0) (dsound ordinal 1, slot 0x43d2a4): the IDirectSound's word.
inline int32_t ds_create(u32* out) {
    return (**reinterpret_cast<int32_t(__stdcall**)(const void*, u32*, void*)>(0x43d2a4))(nullptr, out, nullptr);
}
inline void set_active_window(void* w) { (**reinterpret_cast<void*(__stdcall**)(void*)>(0x43d3e0))(w); }
inline void* module_handle() { return (**reinterpret_cast<void*(__stdcall**)(const char*)>(0x43d2d8))(nullptr); }
inline void create_directory(const char* path) { (**reinterpret_cast<int(__stdcall**)(const char*, void*)>(0x43d300))(path, nullptr); }
#elif defined(PUX_STANDALONE)
// The real DirectInput (dinput.dll), as the original.
inline int32_t di_create(void* inst, u32 version, u32* out) {
    return DirectInputCreateA(inst, version, reinterpret_cast<void**>(out), nullptr);
}
inline u32 tick_count() { return GetTickCount(); }
// DirectSoundCreate(0, out, 0): dsound.dll's, as the original (which imports it by ordinal).
inline int32_t ds_create(u32* out) { return DirectSoundCreate(nullptr, reinterpret_cast<void**>(out), nullptr); }
inline void set_active_window(void* w) { SetActiveWindow(w); }
inline void* module_handle() { return GetModuleHandleA(nullptr); }
inline void create_directory(const char* path) { CreateDirectoryA(path, nullptr); }
#else
int32_t di_create(void* inst, u32 version, u32* out);  // the emulated IDirectInputA (DirectInput 7)
extern u32 (*tick_count_hook)();                         // GetTickCount: a live millisecond clock by default
int32_t ds_create(u32* out);  // the emulated IDirectSound (sys_sound.cpp); DSERR_NODRIVER until sound_open
// The emulated DirectSound's output (sys_sound.cpp), for the native program:
// sound_open(rate) once an output stream exists (before the game starts);
// sound_mix fills the next frames (interleaved stereo float), on its audio thread.
void sound_open(int rate);
void sound_mix(float* out, int frames);
inline u32 tick_count() { return tick_count_hook(); }
inline void set_active_window(void*) {}
inline void* module_handle() { return nullptr; }
void create_directory(const char* path);  // under crt::game_dir ('\\' as the separator)
// The native program's side (above).
void input_key(u32 dik, bool down);
void input_mouse_motion(int32_t dx, int32_t dy);
void input_mouse_wheel(int32_t dz);
void input_mouse_button(u32 button, bool down);
void input_joystick(bool attached);
void input_joystick_axis(u32 axis, int32_t value);
void input_joystick_button(u32 button, bool down);
void input_focus(bool focused);
u32 dik_from_hid(u32 usage);  // 0: no DirectInput key
#endif

}  // namespace pux::game::sys
// ---- end of input (area: platform) ------------------------------------------
