#include "game/sys.h"

#include <stdarg.h>
#include "game/game.h"

#ifdef PUX_SUBST
namespace pux::pue2::game::sys {
void log(void* game, const char* fmt, ...) {
    // The original's log reads its varargs from the stack: forward the frame.
    va_list ap;
    va_start(ap, fmt);
    using Fn = void(PUX_CDECL*)(void*, const char*, void*, void*, void*, void*);
    void** a = reinterpret_cast<void**>(ap);
    orig<Fn>(0x414020)(game, fmt, a[0], a[1], a[2], a[3]);
    va_end(ap);
}
}  // namespace pux::pue2::game::sys
#elif !defined(PUX_STANDALONE)  // the standalone exe's: src/pickup/platform.cpp
#include "game/startup.h"  // game_log_line_0x414020
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#if defined(__EMSCRIPTEN__)
#include "web/yield.h"
#endif

namespace pux::pue2::game::sys {
namespace {
void steady_qpc(i64* v) {
    *v = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void steady_qpf(i64* v) { *v = 1000000000; }
}  // namespace
void (*qpc_hook)(i64*) = steady_qpc;
void (*qpf_hook)(i64*) = steady_qpf;

bool quit_posted = false;
int quit_code = 0;
void post_quit(int code) { quit_posted = true, quit_code = code; }
void sleep(u32 ms) {
    if (net_thread_sleep(ms)) return;  // a link thread: it may be killed meanwhile (sys_net.cpp)
#if defined(__EMSCRIPTEN__)
    pux::web::sleep(ms);  // the page gets its turn meanwhile (src/web/yield.h, 10.7.2)
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}

// 0x414020: the line formatted into 0x100 bytes as the original's vsprintf
// buffer, then the console's (game_log_line_0x414020, startup.h); with
// PUX_LOG set also to stderr; and to log_hook (pux-game's crash log, 10.10).
void (*log_hook)(const char* line) = nullptr;
void log(void* game, const char* fmt, ...) {
    char text[0x100];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    if (game) game_log_line_0x414020(game, text);
    static const bool on = std::getenv("PUX_LOG") != nullptr;
    if (on) std::fprintf(stderr, "%s\n", text);
    if (log_hook) log_hook(text);
}
}  // namespace pux::pue2::game::sys
#endif

// ---- startup & window (area: startup) ---------------------------------------
// Natively: a message queue the program fills (post_message) and the window
// procedure of register_class reads; no dialog; the settings folder from
// folder_path_hook. (MCI and the mixer: sys_cd.cpp.)
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include <cctype>
#include <ctime>
#include <deque>
#include <filesystem>

namespace pux::pue2::game::sys {
namespace {
std::deque<Msg> g_queue;
WndProc g_proc = nullptr;
void* default_create_window(const char*, int, int) { return arena_handle(); }
bool default_folder_path(int32_t, char* out) {
    std::error_code ec;
    const std::string cwd = std::filesystem::current_path(ec).string();
    if (ec || cwd.size() >= 260) return false;
    std::snprintf(out, 260, "%s", cwd.c_str());
    return true;
}
long PUX_STDCALL native_folder_path(void*, int32_t csidl, void*, u32, char* out) { return folder_path_hook(csidl, out) ? 0 : 1; }
char g_shfolder;  // the "module" load_library returns for shfolder.dll
bool same(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
    return !*a && !*b;
}
}  // namespace

void* (*create_window_hook)(const char*, int, int) = default_create_window;
void (*set_window_text_hook)(void*, const char*) = nullptr;
void (*show_window_hook)(void*, int) = nullptr;
void (*destroy_window_hook)(void*) = nullptr;
void (*events_hook)() = nullptr;
bool (*folder_path_hook)(int32_t, char*) = default_folder_path;

void* arena_handle() { return ::operator new(16); }
void post_message(void* wnd, u32 msg, u32 wparam, u32 lparam) { g_queue.push_back(Msg{wnd, msg, wparam, lparam, 0, 0, 0}); }
int peek_message(Msg* m) {
    cd_poll_notify();  // MM_MCINOTIFY of a CD play that ended (sys_cd.cpp)
    if (g_queue.empty() && events_hook) events_hook();
    if (!g_queue.empty()) {
        *m = g_queue.front();
        g_queue.pop_front();
        return 1;
    }
    if (quit_posted) {  // PostQuitMessage: WM_QUIT once the queue is empty
        quit_posted = false;
        *m = Msg{nullptr, kWmQuit, u32(quit_code), 0, 0, 0, 0};
        return 1;
    }
    return 0;
}
int get_message(Msg* m) {
    while (!peek_message(m)) sleep(1);
    return m->message != kWmQuit;
}
void translate_message(Msg*) {}  // the program posts WM_CHAR itself
void dispatch_message(Msg* m) {
    if (g_proc && m->message != kWmQuit) g_proc(m->wnd, m->message, m->wparam, m->lparam);
}
long def_window_proc(void*, u32, u32, u32) { return 0; }
void set_window_text(void* w, const char* s) {
    if (set_window_text_hook) set_window_text_hook(w, s);
}
void* create_dialog(void*, u32, WndProc) { return nullptr; }
void show_window(void* w, int cmd) {
    if (show_window_hook) show_window_hook(w, cmd);
}
void update_window(void*) {}
void destroy_window(void* w) {
    if (destroy_window_hook) destroy_window_hook(w);
}
int get_version(OsVersion* v) {
    v->major = 5, v->minor = 1, v->build = 2600, v->platform = 2;  // VER_PLATFORM_WIN32_NT
    v->csd[0] = 0;
    return 1;
}
u32 get_drive_type(const char*) { return 3; }  // DRIVE_FIXED: not run from the CD
void set_env(const char*, const char*) {}
void* load_icon(void*, u32) { return nullptr; }
void* load_cursor(void*, u32) { return nullptr; }
u32 register_class(const WndClassEx* c) {
    g_proc = c->proc;
    return 1;
}
int unregister_class(const char*, void*) {
    g_proc = nullptr;
    return 1;
}
int get_system_metrics(int) { return 0; }
void* create_window(u32, const char*, const char* title, u32, int, int, int w, int h, void*, void*, void*, void*) {
    return create_window_hook(title, w, h);
}
void* load_library(const char* name) { return same(name, "shfolder.dll") && folder_path_hook ? &g_shfolder : nullptr; }
void* get_proc_address(void* lib, const char* name) {
    return lib == &g_shfolder && same(name, "SHGetFolderPathA") ? reinterpret_cast<void*>(&native_folder_path) : nullptr;
}
void free_library(void*) {}
int32_t time() { return static_cast<int32_t>(std::time(nullptr)); }
}  // namespace pux::pue2::game::sys
#endif
// ---- end of startup & window (area: startup) ---------------------------------

// ---- input (area: platform; src/game/input.h) -------------------------------
// DirectInput 7 emulated for the native game (sys.h): one IDirectInputA and
// the keyboard, mouse and joystick devices, statics in the image (the arena's
// base), so the game can keep their 32-bit words. Slots and return codes are
// DirectInput's (dinput.h); what the game does not call answers E_NOTIMPL.
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>

#include "cc/ptr32.h"
#include "game/crt.h"

namespace pux::pue2::game::sys {
namespace {
namespace dinput {

using Hr = int32_t;
constexpr Hr kOk = 0, kFalse = 1;                      // DI_OK; S_FALSE (DI_NOEFFECT, DI_BUFFEROVERFLOW)
constexpr Hr kNotImpl = int32_t(0x80004001);           // E_NOTIMPL (no force feedback either)
constexpr Hr kNotRegistered = int32_t(0x80040154);     // DIERR_DEVICENOTREG
constexpr Hr kNotBuffered = int32_t(0x80040207);       // DIERR_NOTBUFFERED
constexpr Hr kInvalidParam = int32_t(0x80070057);      // DIERR_INVALIDPARAM
constexpr Hr kNotAcquired = int32_t(0x8007000c);       // DIERR_NOTACQUIRED
constexpr Hr kInputLost = int32_t(0x8007001e);         // DIERR_INPUTLOST
constexpr Hr kOtherAppHasPrio = int32_t(0x80070005);   // DIERR_OTHERAPPHASPRIO
constexpr Hr kAcquired = int32_t(0x800700aa);          // DIERR_ACQUIRED
constexpr u32 kPeek = 1;                               // DIGDD_PEEK

// GUID_SysKeyboard, GUID_SysMouse (dinput.h); the joystick's instance GUID is ours.
const u8 kGuidKeyboard[16] = {0x61, 0x2b, 0x1d, 0x6f, 0xa0, 0xd5, 0xcf, 0x11, 0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};
const u8 kGuidMouse[16] = {0x60, 0x2b, 0x1d, 0x6f, 0xa0, 0xd5, 0xcf, 0x11, 0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00};
const u8 kGuidJoystick[16] = {'p', 'u', 'x', '-', 'j', 'o', 'y', 's', 't', 'i', 'c', 'k', '-', '0', 0, 0};

struct Record {  // DIDEVICEOBJECTDATA (DirectInput 7)
    u32 ofs, data, time, seq;
};
enum Kind { kKeyboard, kMouse, kJoystick };
struct Device {
    u32 vtable;  // +0x00: the word of kDevVtable
    Kind kind;
    bool created, acquired, overflow;
    u32 coop;                    // SetCooperativeLevel's DISCL_* flags
    u32 buffer;                  // DIPROP_BUFFERSIZE (0: not buffered)
    int32_t lo, hi, dead, sat;  // DIPROP_RANGE, DIPROP_DEADZONE, DIPROP_SATURATION
    std::deque<Record> queue;
};
struct DirectInput {
    u32 vtable;  // +0x00: the word of kDiVtable
};

Device g_keyboard{0, kKeyboard, false, false, false, 0, 0, 0, 0, 0, 0, {}};
Device g_mouse{0, kMouse, false, false, false, 0, 0, 0, 0, 0, 0, {}};
Device g_joystick{0, kJoystick, false, false, false, 0, 0, 0, 0, 0, 0, {}};
DirectInput g_di{0};
u32 g_seq = 0;
bool g_focused = true, g_joystick_attached = false;
int32_t g_axis[6] = {};
bool g_button[32] = {};

Device* device(void* self) { return static_cast<Device*>(self); }
bool same(const void* guid, const u8* k) { return guid && std::memcmp(guid, k, 16) == 0; }

Hr PUX_STDCALL not_impl(void*) { return kNotImpl; }
Hr PUX_STDCALL add_ref(void*) { return 1; }
Hr PUX_STDCALL release(void*) { return 0; }  // statics: nothing to free

// ---- IDirectInputA ----
extern void* const kDevVtable[27];
Hr PUX_STDCALL di_create_device(void*, const void* guid, u32* out, void*) {
    Device* d = same(guid, kGuidKeyboard) ? &g_keyboard
                : same(guid, kGuidMouse)  ? &g_mouse
                : same(guid, kGuidJoystick) && g_joystick_attached ? &g_joystick
                                                                   : nullptr;
    if (!d) return kNotRegistered;
    d->vtable = pux::cc::ptr_bits(const_cast<void**>(kDevVtable));
    d->created = true, d->acquired = false, d->overflow = false, d->coop = 0;
    d->buffer = 0, d->lo = 0, d->hi = 0xffff, d->dead = 0, d->sat = 10000;
    d->queue.clear();
    *out = pux::cc::ptr_bits(d);
    return kOk;
}
using EnumCb = int(PUX_STDCALL*)(const void* instance, void* ref);
Hr PUX_STDCALL di_enum_devices(void*, u32 type, EnumCb cb, void* ref, u32) {
    if ((type & 0xff) != 4 || !g_joystick_attached) return kOk;  // DIDEVTYPE_JOYSTICK, attached only
    u8 inst[0x244] = {};  // DIDEVICEINSTANCEA: size, guidInstance +4, guidProduct +0x14, dwDevType +0x24, names +0x28 / +0x12c
    const u32 size = sizeof inst, type_ = 0x404;  // a gamepad
    std::memcpy(inst, &size, 4);
    std::memcpy(inst + 0x4, kGuidJoystick, 16);
    std::memcpy(inst + 0x14, kGuidJoystick, 16);
    std::memcpy(inst + 0x24, &type_, 4);
    std::strcpy(reinterpret_cast<char*>(inst + 0x28), "Joystick");
    std::strcpy(reinterpret_cast<char*>(inst + 0x12c), "Joystick");
    cb(inst, ref);
    return kOk;
}
Hr PUX_STDCALL di_device_status(void*, const void* guid) {
    if (same(guid, kGuidKeyboard) || same(guid, kGuidMouse)) return kOk;
    return same(guid, kGuidJoystick) && g_joystick_attached ? kOk : kNotRegistered;
}
void* const kDiVtable[8] = {
    reinterpret_cast<void*>(&not_impl),         reinterpret_cast<void*>(&add_ref),
    reinterpret_cast<void*>(&release),          reinterpret_cast<void*>(&di_create_device),
    reinterpret_cast<void*>(&di_enum_devices),  reinterpret_cast<void*>(&di_device_status),
    reinterpret_cast<void*>(&not_impl),         reinterpret_cast<void*>(&not_impl),
};

// ---- IDirectInputDevice2A ----
Hr PUX_STDCALL dev_query(void* self, const void*, u32* out) {  // IDirectInputDevice2A: the same object
    *out = pux::cc::ptr_bits(self);
    return kOk;
}
Hr PUX_STDCALL dev_caps(void* self, void* caps) {  // DIDEVCAPS: size, flags, type, axes, buttons, POVs
    u32* c = static_cast<u32*>(caps);
    if (c[0] < 0x18) return kInvalidParam;
    const Kind k = device(self)->kind;
    c[1] = k == kJoystick ? 0x3u : 0x1u;  // DIDC_ATTACHED (| DIDC_POLLEDDEVICE)
    c[2] = k == kKeyboard ? 0x403u : k == kMouse ? 0x202u : 0x404u;
    c[3] = k == kJoystick ? 6u : k == kMouse ? 3u : 0u;
    c[4] = k == kJoystick ? 32u : k == kMouse ? 4u : 256u;
    c[5] = 0;
    return kOk;
}
Hr PUX_STDCALL dev_set_property(void* self, const void* prop, const void* header) {
    Device* d = device(self);
    const u32* h = static_cast<const u32*>(header);  // DIPROPHEADER (0x10), then the value(s)
    switch (reinterpret_cast<uintptr_t>(prop)) {     // MAKEDIPROPERTY(n)
    case 1:                                          // DIPROP_BUFFERSIZE
        if (d->acquired) return kAcquired;
        d->buffer = h[4];
        break;
    case 4: d->lo = int32_t(h[4]), d->hi = int32_t(h[5]); break;  // DIPROP_RANGE
    case 5: d->dead = int32_t(h[4]); break;                       // DIPROP_DEADZONE
    case 6: d->sat = int32_t(h[4]); break;                        // DIPROP_SATURATION
    default: break;                                               // axis mode, calibration: as asked
    }
    return kOk;
}
Hr PUX_STDCALL dev_acquire(void* self) {
    Device* d = device(self);
    if (!g_focused) return kOtherAppHasPrio;
    if (d->acquired) return kFalse;
    d->acquired = true;
    return kOk;
}
Hr PUX_STDCALL dev_unacquire(void* self) {
    Device* d = device(self);
    if (!d->acquired) return kFalse;
    d->acquired = false;
    d->queue.clear();
    return kOk;
}
// An axis from SDL's -32768..32767: the dead zone and saturation (10000ths of
// the half range around the centre), then the range.
int32_t axis_value(const Device& d, int32_t v) {
    double n = v < 0 ? v / 32768.0 : v / 32767.0;
    const double a = std::fabs(n), dz = d.dead / 10000.0, sat = d.sat / 10000.0;
    const double m = a <= dz ? 0.0 : (a >= sat || sat <= dz) ? 1.0 : (a - dz) / (sat - dz);
    n = n < 0 ? -m : m;
    return d.lo + int32_t(std::llround((n + 1.0) * 0.5 * (double(d.hi) - double(d.lo))));
}
Hr PUX_STDCALL dev_state(void* self, u32 size, void* out) {
    Device* d = device(self);
    if (!d->acquired) return g_focused ? kNotAcquired : kInputLost;
    if (d->kind != kJoystick || size != 0x50) return kInvalidParam;
    int32_t s[12] = {};  // DIJOYSTATE: lX lY lZ lRx lRy lRz, rglSlider[2], rgdwPOV[4]; rgbButtons[32]
    for (int i = 0; i < 6; ++i) s[i] = axis_value(*d, g_axis[i]);
    for (int i = 8; i < 12; ++i) s[i] = -1;  // POV centred
    std::memcpy(out, s, sizeof s);
    u8* b = static_cast<u8*>(out) + 0x30;
    for (int i = 0; i < 32; ++i) b[i] = g_button[i] ? 0x80 : 0;
    return kOk;
}
Hr PUX_STDCALL dev_data(void* self, u32 cb, void* rgdod, u32* inout, u32 flags) {
    Device* d = device(self);
    if (!d->acquired) return g_focused ? kNotAcquired : kInputLost;
    if (!d->buffer) return kNotBuffered;
    if (cb != sizeof(Record)) return kInvalidParam;
    const u32 n = u32(std::min<size_t>(*inout, d->queue.size()));
    if (rgdod)
        for (u32 i = 0; i < n; ++i) std::memcpy(static_cast<u8*>(rgdod) + i * sizeof(Record), &d->queue[i], sizeof(Record));
    const bool over = d->overflow;
    if (!(flags & kPeek)) d->queue.erase(d->queue.begin(), d->queue.begin() + n), d->overflow = false;
    *inout = n;
    return over ? kFalse : kOk;
}
Hr PUX_STDCALL dev_set_format(void*, const void*) { return kOk; }
// Kept for the native program: an acquired DISCL_EXCLUSIVE mouse is one
// Windows hides the pointer for (mouse_exclusive).
Hr PUX_STDCALL dev_set_cooperative(void* self, void*, u32 flags) {
    device(self)->coop = flags;
    return kOk;
}
Hr PUX_STDCALL dev_create_effect(void*, const void*, const void*, u32*, void*) { return kNotImpl; }
Hr PUX_STDCALL dev_poll(void* self) {
    Device* d = device(self);
    if (!d->acquired) return g_focused ? kNotAcquired : kInputLost;
    return d->kind == kJoystick ? kOk : kFalse;  // a polled joystick; DI_NOEFFECT for the others
}
#define PUX_DI_FN(f) reinterpret_cast<void*>(&f)
void* const kDevVtable[27] = {
    PUX_DI_FN(dev_query),       PUX_DI_FN(add_ref),         PUX_DI_FN(release),
    PUX_DI_FN(dev_caps),        PUX_DI_FN(not_impl),        PUX_DI_FN(not_impl),           // EnumObjects, GetProperty
    PUX_DI_FN(dev_set_property), PUX_DI_FN(dev_acquire),    PUX_DI_FN(dev_unacquire),
    PUX_DI_FN(dev_state),       PUX_DI_FN(dev_data),        PUX_DI_FN(dev_set_format),
    PUX_DI_FN(not_impl),        PUX_DI_FN(dev_set_cooperative), PUX_DI_FN(not_impl),       // SetEventNotification, GetObjectInfo
    PUX_DI_FN(not_impl),        PUX_DI_FN(not_impl),        PUX_DI_FN(not_impl),           // GetDeviceInfo, RunControlPanel, Initialize
    PUX_DI_FN(dev_create_effect), PUX_DI_FN(not_impl),      PUX_DI_FN(not_impl),           // EnumEffects, GetEffectInfo
    PUX_DI_FN(not_impl),        PUX_DI_FN(not_impl),        PUX_DI_FN(not_impl),           // GetForceFeedbackState, SendForceFeedbackCommand, EnumCreatedEffectObjects
    PUX_DI_FN(not_impl),        PUX_DI_FN(dev_poll),        PUX_DI_FN(not_impl),           // Escape, Poll, SendDeviceData
};
#undef PUX_DI_FN

void push(Device& d, u32 ofs, u32 data) {
    if (!d.created || !d.acquired || !d.buffer) return;
    if (d.queue.size() >= d.buffer) {
        d.overflow = true;
        return;
    }
    d.queue.push_back(Record{ofs, data, tick_count(), ++g_seq});
}

u32 steady_ms() {
    using namespace std::chrono;
    return u32(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// USB HID usages (SDL's scancodes) 0..0xe7 to DirectInput key codes.
const u8 kDikFromHid[0xe8] = {
    0,    0,    0,    0,    0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26,  // 0x00: a..l
    0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c, 0x02, 0x03,  // 0x10: m..z, 1 2
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x1c, 0x01, 0x0e, 0x0f, 0x39, 0x0c, 0x0d, 0x1a,  // 0x20: 3..0, Enter Esc Bksp Tab Space - = [
    0x1b, 0x2b, 0x2b, 0x27, 0x28, 0x29, 0x33, 0x34, 0x35, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40,  // 0x30: ] \ # ; ' ` , . / Caps F1..F6
    0x41, 0x42, 0x43, 0x44, 0x57, 0x58, 0xb7, 0x46, 0xc5, 0xd2, 0xc7, 0xc9, 0xd3, 0xcf, 0xd1, 0xcd,  // 0x40: F7..F12 PrtSc Scroll Pause Ins Home PgUp Del End PgDn Right
    0xcb, 0xd0, 0xc8, 0x45, 0xb5, 0x37, 0x4a, 0x4e, 0x9c, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47,  // 0x50: Left Down Up NumLock KP/ KP* KP- KP+ KPEnter KP1..KP7
    0x48, 0x49, 0x52, 0x53, 0x56, 0xdd, 0,    0x8d, 0x64, 0x65, 0x66, 0,    0,    0,    0,    0,     // 0x60: KP8 KP9 KP0 KP. NonUS\ App, KP= F13..F15
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0x70
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0x80
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0x90
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0xa0
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0xb0
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0xc0
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     // 0xd0
    0x1d, 0x2a, 0x38, 0xdb, 0x9d, 0x36, 0xb8, 0xdc,                                                  // 0xe0: LCtrl LShift LAlt LGui RCtrl RShift RAlt RGui
};

}  // namespace dinput
}  // namespace

u32 (*tick_count_hook)() = dinput::steady_ms;

int32_t di_create(void*, u32, u32* out) {
    dinput::g_di.vtable = pux::cc::ptr_bits(const_cast<void**>(dinput::kDiVtable));
    *out = pux::cc::ptr_bits(&dinput::g_di);
    return dinput::kOk;
}

void create_directory(const char* path) {
    std::string p = std::string(crt::base_dir(path)) + "/" + path;
    std::replace(p.begin(), p.end(), '\\', '/');
    std::error_code ec;
    std::filesystem::create_directories(p, ec);
}

void input_key(u32 dik, bool down) {
    if (dik && dik < 0x100) dinput::push(dinput::g_keyboard, dik, down ? 0x80u : 0u);
}
void input_mouse_motion(int32_t dx, int32_t dy) {
    if (dx) dinput::push(dinput::g_mouse, 0, u32(dx));  // DIMOFS_X
    if (dy) dinput::push(dinput::g_mouse, 4, u32(dy));  // DIMOFS_Y
}
void input_mouse_wheel(int32_t dz) {
    if (dz) dinput::push(dinput::g_mouse, 8, u32(dz));  // DIMOFS_Z
}
void input_mouse_button(u32 button, bool down) {
    if (button < 4) dinput::push(dinput::g_mouse, 0xc + button, down ? 0x80u : 0u);  // DIMOFS_BUTTON0..3
}
void input_joystick(bool attached) {
    dinput::g_joystick_attached = attached;
    if (!attached) dinput::g_joystick.acquired = false;
}
void input_joystick_axis(u32 axis, int32_t value) {
    if (axis < 6) dinput::g_axis[axis] = value;
}
void input_joystick_button(u32 button, bool down) {
    if (button < 32) dinput::g_button[button] = down;
}
void input_focus(bool focused) {
    dinput::g_focused = focused;
    if (focused) return;
    for (dinput::Device* d : {&dinput::g_keyboard, &dinput::g_mouse, &dinput::g_joystick}) d->acquired = false, d->queue.clear();
}
u32 dik_from_hid(u32 usage) { return usage < sizeof dinput::kDikFromHid ? dinput::kDikFromHid[usage] : 0; }
bool mouse_exclusive() {
    const dinput::Device& m = dinput::g_mouse;
    return m.created && m.acquired && (m.coop & 1);  // DISCL_EXCLUSIVE
}

}  // namespace pux::pue2::game::sys
#endif
// ---- end of input (area: platform) ------------------------------------------
