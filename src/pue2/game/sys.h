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

namespace pux::pue2::game::sys {

#ifdef PUX_SUBST
// Pickup.exe's IAT: QueryPerformanceCounter 0x43c2b8, QueryPerformanceFrequency 0x43c2bc.
inline void qpc(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43c2b8))(v); }
inline void qpf(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43c2bc))(v); }
inline void post_quit(int code) { (**reinterpret_cast<void(__stdcall**)(int)>(0x43c414))(code); }  // PostQuitMessage
inline void sleep(u32 ms) { (**reinterpret_cast<void(__stdcall**)(u32)>(0x43c2c0))(ms); }  // Sleep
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

// 0x414020: the game's debug log, printf-like, cdecl (game object, format, ...).
// Not ported yet: the original's in the substitution build; natively stderr
// when PUX_LOG is set.
void log(void* game, const char* fmt, ...);

}  // namespace pux::pue2::game::sys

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

namespace pux::pue2::game::sys {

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
    return import_slot<int(__stdcall*)(Msg*, void*, u32, u32, u32)>(0x43c410)(m, nullptr, 0, 0, 1);
}
inline int get_message(Msg* m) { return import_slot<int(__stdcall*)(Msg*, void*, u32, u32)>(0x43c3f8)(m, nullptr, 0, 0); }
inline void translate_message(Msg* m) { import_slot<int(__stdcall*)(Msg*)>(0x43c408)(m); }
inline void dispatch_message(Msg* m) { import_slot<long(__stdcall*)(Msg*)>(0x43c3dc)(m); }
inline long def_window_proc(void* w, u32 msg, u32 wp, u32 lp) {
    return import_slot<long(__stdcall*)(void*, u32, u32, u32)>(0x43c3e0)(w, msg, wp, lp);
}
inline void set_window_text(void* w, const char* s) { import_slot<int(__stdcall*)(void*, const char*)>(0x43c40c)(w, s); }
inline void* create_dialog(void* inst, u32 id, WndProc proc) {  // CreateDialogParamA(inst, id, 0, proc, 0)
    return import_slot<void*(__stdcall*)(void*, u32, void*, WndProc, u32)>(0x43c400)(inst, id, nullptr, proc, 0);
}
inline void show_window(void* w, int cmd) { import_slot<int(__stdcall*)(void*, int)>(0x43c404)(w, cmd); }
inline void update_window(void* w) { import_slot<int(__stdcall*)(void*)>(0x43c3fc)(w); }
inline void destroy_window(void* w) { import_slot<int(__stdcall*)(void*)>(0x43c3f4)(w); }
inline int get_version(OsVersion* v) { return import_slot<int(__stdcall*)(OsVersion*)>(0x43c2a8)(v); }
inline u32 get_drive_type(const char* root) { return import_slot<u32(__stdcall*)(const char*)>(0x43c2ec)(root); }
inline void set_env(const char* name, const char* value) {
    import_slot<int(__stdcall*)(const char*, const char*)>(0x43c2f0)(name, value);
}
inline void* load_icon(void* inst, u32 id) { return import_slot<void*(__stdcall*)(void*, u32)>(0x43c3f0)(inst, id); }
inline void* load_cursor(void* inst, u32 id) { return import_slot<void*(__stdcall*)(void*, u32)>(0x43c3ec)(inst, id); }
inline u32 register_class(const WndClassEx* c) { return import_slot<u32(__stdcall*)(const WndClassEx*)>(0x43c3e8)(c); }
inline int unregister_class(const char* name, void* inst) {
    return import_slot<int(__stdcall*)(const char*, void*)>(0x43c3e4)(name, inst);
}
inline int get_system_metrics(int i) { return import_slot<int(__stdcall*)(int)>(0x43c3d4)(i); }
inline void* create_window(u32 ex, const char* cls, const char* title, u32 style, int x, int y, int w, int h, void* parent,
                           void* menu, void* inst, void* param) {
    using Fn = void*(__stdcall*)(u32, const char*, const char*, u32, int, int, int, int, void*, void*, void*, void*);
    return import_slot<Fn>(0x43c3d0)(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
}
inline void* load_library(const char* name) { return import_slot<void*(__stdcall*)(const char*)>(0x43c2e0)(name); }
inline void* get_proc_address(void* lib, const char* name) {
    return import_slot<void*(__stdcall*)(void*, const char*)>(0x43c300)(lib, name);
}
inline void free_library(void* lib) { import_slot<int(__stdcall*)(void*)>(0x43c2dc)(lib); }
inline u32 mixer_set_details(u32 mixer, MixerDetails* d, u32 flags) {  // mixerSetControlDetails
    return import_slot<u32(__stdcall*)(u32, MixerDetails*, u32)>(0x43c42c)(mixer, d, flags);
}
inline u32 mixer_get_details(u32 mixer, MixerDetails* d, u32 flags) {  // mixerGetControlDetailsA
    return import_slot<u32(__stdcall*)(u32, MixerDetails*, u32)>(0x43c420)(mixer, d, flags);
}
inline u32 mixer_get_line_info(u32 mixer, void* line, u32 flags) {  // mixerGetLineInfoA (MIXERLINEA)
    return import_slot<u32(__stdcall*)(u32, void*, u32)>(0x43c428)(mixer, line, flags);
}
inline u32 mixer_get_line_controls(u32 mixer, void* controls, u32 flags) {  // mixerGetLineControlsA (MIXERLINECONTROLSA)
    return import_slot<u32(__stdcall*)(u32, void*, u32)>(0x43c424)(mixer, controls, flags);
}
inline u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) {  // mciSendCommandA
    return import_slot<u32(__stdcall*)(u32, u32, u32, void*)>(0x43c41c)(id, msg, flags, params);
}
inline int32_t time() { return import_slot<int32_t(__cdecl*)(void*)>(0x43c354)(nullptr); }  // msvcrt time(0)
#elif defined(PUX_STANDALONE)
// The real window, messages and dialog. The dialog template (0x65, 0x66) is a
// resource of the original's, loaded from PickupOriginal.exe as a data file
// (src/pickup/win32.h). MCI and the mixer (the CD music): src/pickup/cd.cpp,
// the emulation over the track files or winmm.dll's (the first CD drive,
// Windows' CD volume) as the original's (milestone 6.7).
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
u32 mixer_set_details(u32 m, MixerDetails* d, u32 flags);
u32 mixer_get_details(u32 m, MixerDetails* d, u32 flags);
u32 mixer_get_line_info(u32 m, void* line, u32 flags);
u32 mixer_get_line_controls(u32 m, void* c, u32 flags);
u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params);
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
void cd_folder(const char* path);  // the program's side: the folder of TrackNN.wav or .ogg
// The program's side: tracks not in the folder, n's whole WAV or Ogg Vorbis file
// (malloc'd; data null: only whether there is one). The web page's (cdemu::set_reader).
void cd_reader(bool (*reader)(u32 n, u8** data, u32* size));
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

}  // namespace pux::pue2::game::sys
// ---- end of startup & window (area: startup) ---------------------------------

// ---- input (area: platform; src/game/input.h) -------------------------------
// DirectInput and the other Windows calls of the input devices and the input
// handler. In the substitution build through Pickup.exe's import slots
// (DirectInputCreateA 0x43c298, GetTickCount 0x43c2d8, SetActiveWindow
// 0x43c3d8, GetModuleHandleA 0x43c2d4, CreateDirectoryA 0x43c2f4), so pxrec's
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

namespace pux::pue2::game::sys {

#ifdef PUX_SUBST
// DirectInputCreateA(instance, version, out, 0): the IDirectInputA's word.
inline int32_t di_create(void* inst, u32 version, u32* out) {
    return (**reinterpret_cast<int32_t(__stdcall**)(void*, u32, u32*, void*)>(0x43c298))(inst, version, out, nullptr);
}
inline u32 tick_count() { return (**reinterpret_cast<u32(__stdcall**)()>(0x43c2d8))(); }
// DirectSoundCreate(0, out, 0) (dsound ordinal 1, slot 0x43c2a0): the IDirectSound's word.
inline int32_t ds_create(u32* out) {
    return (**reinterpret_cast<int32_t(__stdcall**)(const void*, u32*, void*)>(0x43c2a0))(nullptr, out, nullptr);
}
inline void set_active_window(void* w) { (**reinterpret_cast<void*(__stdcall**)(void*)>(0x43c3d8))(w); }
inline void* module_handle() { return (**reinterpret_cast<void*(__stdcall**)(const char*)>(0x43c2d4))(nullptr); }
inline void create_directory(const char* path) { (**reinterpret_cast<int(__stdcall**)(const char*, void*)>(0x43c2f4))(path, nullptr); }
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
// sound_focus(focused): the window lost or got the focus. Without it the
// buffers are muted, as DirectSound mutes buffers without DSBCAPS_GLOBALFOCUS or
// DSBCAPS_STICKYFOCUS; they keep playing silently. The CD music is not muted.
void sound_focus(bool focused);
// Each line of the game's log (log above), for the crash log's last lines
// (pux-game sets it, src/crash); null: none.
extern void (*log_hook)(const char* line);
inline u32 tick_count() { return tick_count_hook(); }
inline void set_active_window(void*) {}
inline void* module_handle() { return nullptr; }
void create_directory(const char* path);  // under crt::base_dir ('\\' as the separator)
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
// The game holds the mouse as the original's exclusive DirectInput mouse
// (acquired, DISCL_EXCLUSIVE): Windows hides the pointer then, the native
// program too (SDL's relative mouse mode).
bool mouse_exclusive();
#endif

}  // namespace pux::pue2::game::sys
// ---- end of input (area: platform) ------------------------------------------

// ---- network (area: platform; milestone 7) ----------------------------------
// What the network links (src/game/net*.h) take from the system: Winsock 1.1
// (WSOCK32, which the original imports by ordinal), the threads that receive
// and ping, and the critical sections that guard the links' queues. In the
// substitution build through Pickup.exe's import slots, so pxrec's PXNETLOG
// hooks (0x43c438..0x43c464) log our calls as the original's; in our
// standalone exe the same calls, imported by name (src/pickup/win32.h; pxrec
// hooks them there, milestone 7.4); natively from sys_net.cpp, over BSD
// sockets and pthreads (milestone 7.5).
// Sockets, thread handles and hostent / sockaddr fields are the 32-bit words
// and layouts of the original: a socket is a u32 (INVALID_SOCKET 0xffffffff),
// a sockaddr is raw bytes (sockaddr_in 0x10, sockaddr_ipx 0x0e), a hostent is
// +0 name, +4 aliases, +8 address type (u16), +0xa length (u16), +0xc the
// address list (a pointer to pointers). A critical section is the 0x18 bytes
// of a CRITICAL_SECTION inside the game object.
namespace pux::pue2::game::sys {

using ThreadProc = u32(PUX_STDCALL*)(void* param);
constexpr u32 kInvalidSocket = 0xffffffffu;
constexpr int32_t kSocketError = -1;

#ifdef PUX_SUBST
inline int32_t wsa_startup(u32 version, void* data) {  // #115 (WSADATA: 0x190 bytes)
    return import_slot<int32_t(__stdcall*)(u32, void*)>(0x43c448)(version, data);
}
inline u32 net_socket(int32_t af, int32_t type, int32_t proto) {  // #23
    return import_slot<u32(__stdcall*)(int32_t, int32_t, int32_t)>(0x43c444)(af, type, proto);
}
inline int32_t net_bind(u32 s, const void* addr, int32_t len) {  // #2
    return import_slot<int32_t(__stdcall*)(u32, const void*, int32_t)>(0x43c438)(s, addr, len);
}
inline int32_t net_setsockopt(u32 s, int32_t level, int32_t name, const void* v, int32_t len) {  // #21
    return import_slot<int32_t(__stdcall*)(u32, int32_t, int32_t, const void*, int32_t)>(0x43c43c)(s, level, name, v, len);
}
inline int32_t net_sendto(u32 s, const void* buf, int32_t len, int32_t flags, const void* to, int32_t tolen) {  // #20
    using Fn = int32_t(__stdcall*)(u32, const void*, int32_t, int32_t, const void*, int32_t);
    return import_slot<Fn>(0x43c44c)(s, buf, len, flags, to, tolen);
}
inline int32_t net_recvfrom(u32 s, void* buf, int32_t len, int32_t flags, void* from, int32_t* fromlen) {  // #17
    using Fn = int32_t(__stdcall*)(u32, void*, int32_t, int32_t, void*, int32_t*);
    return import_slot<Fn>(0x43c454)(s, buf, len, flags, from, fromlen);
}
inline int32_t net_closesocket(u32 s) { return import_slot<int32_t(__stdcall*)(u32)>(0x43c450)(s); }  // #3
inline u8* net_gethostbyname(const char* name) { return import_slot<u8*(__stdcall*)(const char*)>(0x43c460)(name); }  // #52
inline u8* net_gethostbyaddr(const void* addr, int32_t len, int32_t type) {  // #51
    return import_slot<u8*(__stdcall*)(const void*, int32_t, int32_t)>(0x43c464)(addr, len, type);
}
inline u32 net_inet_addr(const char* s) { return import_slot<u32(__stdcall*)(const char*)>(0x43c45c)(s); }  // #10
inline char* net_inet_ntoa(u32 in) { return import_slot<char*(__stdcall*)(u32)>(0x43c458)(in); }  // #11
inline u16 net_htons(u16 v) { return import_slot<u16(__stdcall*)(u16)>(0x43c440)(v); }  // #9
inline u16 net_ntohs(u16 v) { return import_slot<u16(__stdcall*)(u16)>(0x43c434)(v); }  // #15
// CreateThread(0, 0, proc, param, 0, tid): the handle's word.
inline u32 create_thread(ThreadProc proc, void* param, u32* tid) {
    using Fn = u32(__stdcall*)(void*, u32, ThreadProc, void*, u32, u32*);
    return import_slot<Fn>(0x43c2b4)(nullptr, 0, proc, param, 0, tid);
}
inline int32_t terminate_thread(u32 h, u32 code) { return import_slot<int32_t(__stdcall*)(u32, u32)>(0x43c2c8)(h, code); }
inline int32_t close_handle(u32 h) { return import_slot<int32_t(__stdcall*)(u32)>(0x43c2cc)(h); }
inline void cs_init(void* cs) { import_slot<void(__stdcall*)(void*)>(0x43c2ac)(cs); }
inline void cs_delete(void* cs) { import_slot<void(__stdcall*)(void*)>(0x43c2b0)(cs); }
inline void cs_enter(void* cs) { import_slot<void(__stdcall*)(void*)>(0x43c2c4)(cs); }
inline void cs_leave(void* cs) { import_slot<void(__stdcall*)(void*)>(0x43c2e4)(cs); }
#elif defined(PUX_STANDALONE)
inline int32_t wsa_startup(u32 version, void* data) { return WSAStartup(u16(version), data); }
inline u32 net_socket(int32_t af, int32_t type, int32_t proto) { return socket(af, type, proto); }
inline int32_t net_setsockopt(u32 s, int32_t level, int32_t name, const void* v, int32_t len) {
    return setsockopt(s, level, name, v, len);
}
// Through the relay client when PUX_RELAY is set (sys_winsock.cpp, 7.8).
int32_t net_bind(u32 s, const void* addr, int32_t len);
int32_t net_sendto(u32 s, const void* buf, int32_t len, int32_t flags, const void* to, int32_t tolen);
int32_t net_recvfrom(u32 s, void* buf, int32_t len, int32_t flags, void* from, int32_t* fromlen);
int32_t net_closesocket(u32 s);
inline u8* net_gethostbyname(const char* name) { return static_cast<u8*>(gethostbyname(name)); }
inline u8* net_gethostbyaddr(const void* addr, int32_t len, int32_t type) { return static_cast<u8*>(gethostbyaddr(addr, len, type)); }
inline u32 net_inet_addr(const char* s) { return u32(inet_addr(s)); }
inline char* net_inet_ntoa(u32 in) { return inet_ntoa(in); }
inline u16 net_htons(u16 v) { return htons(v); }
inline u16 net_ntohs(u16 v) { return ntohs(v); }
inline u32 create_thread(ThreadProc proc, void* param, u32* tid) {
    using Start = unsigned long(__attribute__((stdcall))*)(void*);
    return reinterpret_cast<u32>(CreateThread(nullptr, 0, reinterpret_cast<Start>(proc), param, 0, reinterpret_cast<unsigned long*>(tid)));
}
inline int32_t terminate_thread(u32 h, u32 code) { return TerminateThread(reinterpret_cast<void*>(h), code); }
inline int32_t close_handle(u32 h) { return CloseHandle(reinterpret_cast<void*>(h)); }
inline void cs_init(void* cs) { InitializeCriticalSection(cs); }
inline void cs_delete(void* cs) { DeleteCriticalSection(cs); }
inline void cs_enter(void* cs) { EnterCriticalSection(cs); }
inline void cs_leave(void* cs) { LeaveCriticalSection(cs); }
#else
int32_t wsa_startup(u32 version, void* data);  // BSD sockets (sys_net.cpp, 7.5)
u32 net_socket(int32_t af, int32_t type, int32_t proto);
int32_t net_bind(u32 s, const void* addr, int32_t len);
int32_t net_setsockopt(u32 s, int32_t level, int32_t name, const void* v, int32_t len);
int32_t net_sendto(u32 s, const void* buf, int32_t len, int32_t flags, const void* to, int32_t tolen);
int32_t net_recvfrom(u32 s, void* buf, int32_t len, int32_t flags, void* from, int32_t* fromlen);
int32_t net_closesocket(u32 s);
u8* net_gethostbyname(const char* name);
u8* net_gethostbyaddr(const void* addr, int32_t len, int32_t type);
u32 net_inet_addr(const char* s);
char* net_inet_ntoa(u32 in);
inline u16 net_htons(u16 v) { return u16(v << 8 | v >> 8); }
inline u16 net_ntohs(u16 v) { return u16(v << 8 | v >> 8); }
u32 create_thread(ThreadProc proc, void* param, u32* tid);  // pthreads; the handle is a slot number
int32_t terminate_thread(u32 h, u32 code);
int32_t close_handle(u32 h);
void cs_init(void* cs);
void cs_delete(void* cs);
void cs_enter(void* cs);
void cs_leave(void* cs);
// Native only (sys_net.cpp): sys::sleep in a link thread, which leaves there
// when killed (false: not a link thread); UuidCreate (rpcrt4 elsewhere).
bool net_thread_sleep(u32 ms);
void uuid_create(void* out);
#endif

#if !defined(PUX_SUBST)
// The relay client (sys_relay.cpp, milestone 7.8): with PUX_RELAY=server[:port]
// the host's socket (bound to 19900) registers with pux-relay and the clients'
// sockets (with PUX_RELAY_CODE) send what is for port 19900 there; the links
// see the others at virtual addresses (kRelayClientNet + id, kRelayHostAddr).
// Called by the socket functions of the native game and of our exe.
namespace relay {
constexpr u32 kHostAddr = 0x0100590au;   // 10.89.0.1 (network order): the host, as a client sees it
constexpr u32 kClientNet = 0x0000580au;  // 10.88.x.y: client x * 256 + y, as the host sees it
constexpr u32 kClientPort = 19901;
constexpr int32_t kFrameMax = 0x2000;
constexpr int32_t kConsumed = -2;  // unwrap: a relay frame for the layer itself, or not from the relay
constexpr int32_t kPlain = -3;     // unwrap: not a relayed socket
void bound(u32 s, const void* addr, int32_t len);
bool relayed(u32 s);
// sendto on a relayed socket: the frame for the relay (into frame, kFrameMax) and
// the relay's address; false: send as it is.
bool wrap(u32 s, const void* buf, int32_t len, const void* to, u8* frame, int32_t* frame_len, u8* server);
// A datagram received: the payload (into out, at most cap) and its virtual
// sender (16 Winsock bytes), or kConsumed / kPlain; -1 when larger than cap.
int32_t unwrap(u32 s, const u8* in, int32_t n, const u8* from, void* out, int32_t cap, u8* vfrom);
void tick(u32 s);  // the receive loops: keepalives
void closed(u32 s);
// A client joining by code: the host's virtual address and its text (net_connect).
bool client_target(u32* addr, char* text, u32 cap);
}  // namespace relay
// What the relay client sends with (no relay, no log): the native game's goes
// through the simulated Internet (sys_net.cpp), our exe's to Winsock.
int32_t net_raw_sendto(u32 s, const void* buf, int32_t len, const u8* to);
// A line for the network log (natively pux-net.log; OutputDebugString in our exe).
void net_note(const char* text);
// Milliseconds for the relay client's keepalives: not the game's clock, which
// recordings take call by call (a relayed recording then replays without the
// relay): natively steady_clock, in our exe GetSystemTimeAsFileTime, which
// pxrec does not hook.
u32 net_clock_ms();
#endif

}  // namespace pux::pue2::game::sys
// ---- end of network (area: platform) ----------------------------------------
