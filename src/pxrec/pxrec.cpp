// pxrec: a DINPUT.dll proxy that records, or replays, everything that makes a
// PickUp Express session non-deterministic, and logs the physics bodies'
// states (docs/replay.md). Put DINPUT.dll beside Pickup.exe (C:\PickupRec);
// the game loads it before the system's, and this one forwards to the real
// DirectInput in the system directory.
//
// PXREC=record:<file>   record the session to <file>
// PXREC=replay:<file>   feed <file> back, and compare the bodies' states with it
// PXREC unset            pass everything through (and log nothing)
// PXSCRIPT=<file>        (with record) also inject scripted keyboard input:
//                        lines "<frame> down|up|tap <DIK code, hex>", frame =
//                        the count of the keyboard's GetDeviceData calls (one
//                        per game frame); '#' starts a comment
//
// What is recorded, in call order (the game's main thread only; other threads
// get the real values):
//   QueryPerformanceCounter / QueryPerformanceFrequency / GetTickCount (kernel32),
//   time and srand (msvcrt), every IDirectInputDevice::GetDeviceData and
//   GetDeviceState result (devices numbered in creation order), and after every
//   CcODE::EulerODE (Cc.dll), the body's state array. Clock, seed and input
//   are patched in Pickup.exe's import table and the devices' vtables; nothing
//   on disk changes. A replay reports the first step whose state differs in
//   pxrec.log; when the recording runs out, the game goes on live.
//
// No CRT library: kernel32, user32 and msvcrt.dll's memcpy/memcmp/memset, no
// static constructors.

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef long long i64;
typedef unsigned long long u64;
typedef int BOOL;
typedef void* HANDLE;
typedef long HRESULT;
#define WINAPI __stdcall

extern "C" {
__declspec(dllimport) void* WINAPI LoadLibraryA(const char*);
__declspec(dllimport) void* WINAPI GetProcAddress(void*, const char*);
__declspec(dllimport) void* WINAPI GetModuleHandleA(const char*);
__declspec(dllimport) u32 WINAPI GetSystemDirectoryA(char*, u32);
__declspec(dllimport) BOOL WINAPI VirtualProtect(void*, u32, u32, u32*);
__declspec(dllimport) void* WINAPI VirtualAlloc(void*, u32, u32, u32);
__declspec(dllimport) u32 WINAPI GetCurrentThreadId();
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char*, u32, u32, void*, u32, u32, HANDLE);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, const void*, u32, u32*, void*);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE, void*, u32, u32*, void*);
__declspec(dllimport) u32 WINAPI GetFileSize(HANDLE, u32*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) BOOL WINAPI FlushFileBuffers(HANDLE);
__declspec(dllimport) u32 WINAPI GetEnvironmentVariableA(const char*, char*, u32);
__declspec(dllimport) int __cdecl wsprintfA(char*, const char*, ...);
int _fltused = 0;
}

namespace {

// ---- files ---------------------------------------------------------------------

const HANDLE kInvalid = reinterpret_cast<HANDLE>(-1);
HANDLE g_rec = kInvalid;  // the recording being written
HANDLE g_log = kInvalid;  // pxrec.log
u8 g_buf[1 << 16];
u32 g_used;

void flush_rec() {
    u32 n;
    if (g_rec != kInvalid && g_used) WriteFile(g_rec, g_buf, g_used, &n, nullptr);
    g_used = 0;
}
void put(const void* p, u32 n) {
    if (g_rec == kInvalid) return;
    if (g_used + n > sizeof g_buf) flush_rec();
    if (n > sizeof g_buf) {
        u32 w;
        WriteFile(g_rec, p, n, &w, nullptr);
        return;
    }
    __builtin_memcpy(g_buf + g_used, p, n);
    g_used += n;
}
void log(const char* text) {
    u32 n, len = 0;
    while (text[len]) ++len;
    if (g_log != kInvalid) WriteFile(g_log, text, len, &n, nullptr), FlushFileBuffers(g_log);
}

// ---- the recording ---------------------------------------------------------------
// A record: type (u8), device or 0 (u8), payload size in bytes (u16), a value
// (u32), then the payload.
enum Type : u8 { R_QPC = 1, R_QPF, R_TICK, R_TIME, R_SRAND, R_DIDATA, R_DISTATE, R_ODE, R_DEVICE };
struct Header {
    u8 type, dev;
    u16 size;
    u32 value;
};
const u32 kMagic = 0x31525850;  // "PXR1"

enum Mode { M_OFF, M_RECORD, M_REPLAY } g_mode;
u32 g_main_thread;
bool main_thread() { return GetCurrentThreadId() == g_main_thread; }

void record(Type t, u8 dev, u32 value, const void* payload, u32 size) {
    const Header h = {t, dev, (u16)size, value};
    put(&h, sizeof h);
    if (size) put(payload, size);
}

// Replay: the whole file in memory, a cursor per type.
u8* g_data;
u32 g_data_size;
u32 g_cursor[16];
bool g_ended[16];
u32 g_ode_steps, g_ode_mismatches;

// The next record of type t (and device dev, for input), or null.
const Header* next(Type t, u8 dev = 0) {
    u32& c = g_cursor[t];
    while (c + sizeof(Header) <= g_data_size) {
        const Header* h = reinterpret_cast<const Header*>(g_data + c);
        c += sizeof(Header) + h->size;
        if (h->type == t && (t != R_DIDATA && t != R_DISTATE ? true : h->dev == dev)) return h;
    }
    if (!g_ended[t]) {
        g_ended[t] = true;
        char line[128];
        wsprintfA(line, "recording ended for record type %d: going on live\r\n", (int)t);
        log(line);
    }
    return nullptr;
}
const u8* payload(const Header* h) { return reinterpret_cast<const u8*>(h + 1); }

// ---- import patching --------------------------------------------------------------

bool same_name(const char* a, const char* b) {
    for (;; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = char(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = char(y - 'A' + 'a');
        if (x != y) return false;
        if (!x) return true;
    }
}
// Replaces Pickup.exe's import dll!name with hook; returns the original.
void* patch_import(const char* dll, const char* name, void* hook) {
    u8* base = static_cast<u8*>(GetModuleHandleA(nullptr));
    const u32 pe = *reinterpret_cast<u32*>(base + 0x3c);
    const u32 imports = *reinterpret_cast<u32*>(base + pe + 0x80);
    for (u32* d = reinterpret_cast<u32*>(base + imports); d[3]; d += 5) {  // IMAGE_IMPORT_DESCRIPTOR
        if (!same_name(reinterpret_cast<const char*>(base + d[3]), dll)) continue;
        u32* names = reinterpret_cast<u32*>(base + (d[0] ? d[0] : d[4]));
        u32* slots = reinterpret_cast<u32*>(base + d[4]);
        for (u32 i = 0; names[i]; ++i) {
            if (names[i] & 0x80000000u) continue;  // by ordinal
            if (!same_name(reinterpret_cast<const char*>(base + names[i] + 2), name)) continue;
            void* orig = reinterpret_cast<void*>(slots[i]);
            u32 old;
            VirtualProtect(&slots[i], 4, 0x04 /* PAGE_READWRITE */, &old);
            slots[i] = reinterpret_cast<u32>(hook);
            VirtualProtect(&slots[i], 4, old, &old);
            return orig;
        }
    }
    return nullptr;
}
void patch_slot(void** vtable, int slot, void* hook, void** orig) {
    if (vtable[slot] == hook) return;
    *orig = vtable[slot];
    u32 old;
    VirtualProtect(&vtable[slot], 4, 0x04, &old);
    vtable[slot] = hook;
    VirtualProtect(&vtable[slot], 4, old, &old);
}

// ---- clock, seed ----------------------------------------------------------------------

BOOL(WINAPI* real_qpc)(i64*);
BOOL(WINAPI* real_qpf)(i64*);
u32(WINAPI* real_tick)();
i64(__cdecl* real_time)(i64*);  // msvcrt's time() (32-bit time_t in msvcrt 6: the low half)
void(__cdecl* real_srand)(u32);

u32 real_tick_now() { return real_tick ? real_tick() : 0; }

BOOL WINAPI hook_qpc(i64* v) {
    const BOOL r = real_qpc(v);
    if (!main_thread()) return r;
    if (g_mode == M_RECORD) record(R_QPC, 0, (u32)r, v, 8);
    else if (const Header* h = next(R_QPC)) __builtin_memcpy(v, payload(h), 8);
    return r;
}
BOOL WINAPI hook_qpf(i64* v) {
    const BOOL r = real_qpf(v);
    if (!main_thread()) return r;
    if (g_mode == M_RECORD) record(R_QPF, 0, (u32)r, v, 8);
    else if (const Header* h = next(R_QPF)) __builtin_memcpy(v, payload(h), 8);
    return r;
}
u32 WINAPI hook_tick() {
    u32 r = real_tick();
    if (!main_thread()) return r;
    if (g_mode == M_RECORD) record(R_TICK, 0, r, nullptr, 0);
    else if (const Header* h = next(R_TICK)) r = h->value;
    return r;
}
u32 __cdecl hook_time(u32* t) {
    u32 r = (u32)real_time(nullptr);
    if (main_thread()) {
        if (g_mode == M_RECORD) record(R_TIME, 0, r, nullptr, 0);
        else if (const Header* h = next(R_TIME)) r = h->value;
    }
    if (t) *t = r;
    return r;
}
void __cdecl hook_srand(u32 seed) {
    if (main_thread()) {
        if (g_mode == M_RECORD) record(R_SRAND, 0, seed, nullptr, 0);
        else if (const Header* h = next(R_SRAND)) seed = h->value;
    }
    real_srand(seed);
}

// ---- scripted keyboard input ----------------------------------------------------------

struct Key {
    u32 frame;
    u8 kind;  // 0 down, 1 up, 2 tap (down now, up next frame)
    u8 dik;
};
Key g_script[4096];
u32 g_nscript, g_next_key, g_kbd_frames;
void* g_keyboard;  // the GUID_SysKeyboard device

u32 parse_hex(const char*& p) {
    u32 v = 0;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    for (;; ++p) {
        const char c = *p;
        if (c >= '0' && c <= '9') v = v * 16 + u32(c - '0');
        else if (c >= 'a' && c <= 'f') v = v * 16 + u32(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = v * 16 + u32(c - 'A' + 10);
        else return v;
    }
}
void load_script(const char* path) {
    const HANDLE f = CreateFileA(path, 0x80000000, 1, nullptr, 3, 0x80, nullptr);
    if (f == kInvalid) return log("cannot open the input script\r\n");
    static char text[1 << 16];
    u32 n = 0;
    ReadFile(f, text, sizeof text - 1, &n, nullptr);
    CloseHandle(f);
    text[n] = 0;
    for (const char* p = text; *p && g_nscript < 4096;) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (*p == '#') {
            while (*p && *p != '\n') ++p;
            continue;
        }
        if (*p < '0' || *p > '9') {
            while (*p && *p != '\n') ++p;
            continue;
        }
        u32 frame = 0;
        while (*p >= '0' && *p <= '9') frame = frame * 10 + u32(*p++ - '0');
        while (*p == ' ' || *p == '\t') ++p;
        const u8 kind = *p == 'd' ? 0 : *p == 'u' ? 1 : 2;
        while (*p && *p != ' ' && *p != '\t') ++p;
        while (*p == ' ' || *p == '\t') ++p;
        const u8 dik = (u8)parse_hex(p);
        g_script[g_nscript++] = {frame, kind, dik};
        if (kind == 2) g_script[g_nscript++] = {frame + 1, 1, dik};
        while (*p && *p != '\n') ++p;
    }
    // stable sort by frame (insertion: the script is short)
    for (u32 i = 1; i < g_nscript; ++i)
        for (u32 j = i; j > 0 && g_script[j - 1].frame > g_script[j].frame; --j) {
            const Key t = g_script[j];
            g_script[j] = g_script[j - 1], g_script[j - 1] = t;
        }
    char line[96];
    wsprintfA(line, "input script: %u key events\r\n", g_nscript);
    log(line);
}
// Appends this frame's scripted key events to a GetDeviceData result.
void inject_keys(void* data, u32 elem, u32* inout, u32 room) {
    const u32 frame = g_kbd_frames++;
    while (g_next_key < g_nscript && g_script[g_next_key].frame <= frame) {
        const Key& k = g_script[g_next_key];
        if (!data || elem < 16 || *inout >= room) return;  // no room: next frame
        u32* e = reinterpret_cast<u32*>(static_cast<u8*>(data) + *inout * elem);
        e[0] = k.dik;                   // dwOfs: the DIK code
        e[1] = k.kind == 0 ? 0x80 : 0;  // dwData: down / up
        e[2] = real_tick_now();         // dwTimeStamp
        e[3] = 0x50580000u + g_next_key;  // dwSequence (ours)
        ++*inout;
        ++g_next_key;
    }
}

// ---- DirectInput ------------------------------------------------------------------------
// IDirectInputA (3 CreateDevice) and IDirectInputDeviceA (9 GetDeviceState,
// 10 GetDeviceData) by vtable slot; devices are numbered in creation order.

struct Guid {
    u32 a;
    u16 b, c;
    u8 d[8];
};
void* g_devices[16];
int g_ndevices;
int device_index(void* d) {
    for (int i = 0; i < g_ndevices; ++i)
        if (g_devices[i] == d) return i;
    return 15;
}

HRESULT(WINAPI* real_create_device)(void*, const Guid*, void**, void*);
HRESULT(WINAPI* real_get_state)(void*, u32, void*);
HRESULT(WINAPI* real_get_data)(void*, u32, void*, u32*, u32);

HRESULT WINAPI hook_get_state(void* self, u32 size, void* data) {
    HRESULT r = real_get_state(self, size, data);
    if (!main_thread() || g_mode == M_OFF) return r;
    const u8 dev = (u8)device_index(self);
    if (g_mode == M_RECORD) {
        record(R_DISTATE, dev, (u32)r, data, size);
    } else if (const Header* h = next(R_DISTATE, dev)) {
        r = (HRESULT)h->value;
        __builtin_memcpy(data, payload(h), h->size < size ? h->size : size);
    }
    return r;
}
// DIDEVICEOBJECTDATA is 16 bytes (offset, data, timestamp, sequence).
HRESULT WINAPI hook_get_data(void* self, u32 elem, void* data, u32* inout, u32 flags) {
    const u32 room = inout ? *inout : 0;
    HRESULT r = real_get_data(self, elem, data, inout, flags);
    if (!main_thread() || g_mode == M_OFF || !inout) return r;
    const u8 dev = (u8)device_index(self);
    if (g_mode == M_RECORD) {
        if (self == g_keyboard && g_nscript && r >= 0) inject_keys(data, elem, inout, room);
        record(R_DIDATA, dev, (u32)r, data, data ? *inout * elem : 0);
    } else if (const Header* h = next(R_DIDATA, dev)) {
        r = (HRESULT)h->value;
        u32 n = elem ? h->size / elem : 0;
        if (n > room) n = room;
        if (data && n) __builtin_memcpy(data, payload(h), n * elem);
        *inout = n;
    }
    return r;
}
HRESULT WINAPI hook_create_device(void* self, const Guid* guid, void** out, void* outer) {
    const HRESULT r = real_create_device(self, guid, out, outer);
    if (r >= 0 && out && *out) {
        void** vt = *static_cast<void***>(*out);
        void* o9 = nullptr;
        void* o10 = nullptr;
        patch_slot(vt, 9, reinterpret_cast<void*>(&hook_get_state), &o9);
        patch_slot(vt, 10, reinterpret_cast<void*>(&hook_get_data), &o10);
        if (o9) real_get_state = reinterpret_cast<decltype(real_get_state)>(o9);
        if (o10) real_get_data = reinterpret_cast<decltype(real_get_data)>(o10);
        if (g_ndevices < 15) g_devices[g_ndevices++] = *out;
        static const u32 kKeyboard[4] = {0x6f1d2b61u, 0x11cfd5a0u, 0x4544c7bfu, 0x00005453u};  // GUID_SysKeyboard
        if (guid && !__builtin_memcmp(guid, kKeyboard, 16)) g_keyboard = *out;
        if (g_mode == M_RECORD) record(R_DEVICE, (u8)(g_ndevices - 1), 0, guid, 16);
    }
    return r;
}

// ---- the bodies --------------------------------------------------------------------------
// CcODE: vftable, count of state floats (+4), byte offset of the state (+8).

void(__fastcall* real_euler)(void*, void*, float);

void __fastcall hook_euler(void* self, void* edx, float dt) {
    real_euler(self, edx, dt);
    if (!main_thread() || g_mode == M_OFF) return;
    const u8* o = static_cast<const u8*>(self);
    const int count = *reinterpret_cast<const int*>(o + 4);
    const float* state = reinterpret_cast<const float*>(o + *reinterpret_cast<const int*>(o + 8));
    if (count <= 0 || count > 64) return;
    float rec[65];
    __builtin_memcpy(rec, &dt, 4);
    __builtin_memcpy(rec + 1, state, (u32)count * 4);
    if (g_mode == M_RECORD) {
        record(R_ODE, 0, reinterpret_cast<u32>(self), rec, (u32)(count + 1) * 4);
        return;
    }
    const Header* h = next(R_ODE);
    if (!h) return;
    ++g_ode_steps;
    if (h->size == (u32)(count + 1) * 4 && !__builtin_memcmp(payload(h), rec, h->size)) return;
    if (++g_ode_mismatches > 20) return;
    char line[256];
    wsprintfA(line, "step %u: body %08x (recorded %08x) differs:", g_ode_steps, reinterpret_cast<u32>(self), h->value);
    log(line);
    const u32* a = reinterpret_cast<const u32*>(payload(h));
    const u32* b = reinterpret_cast<const u32*>(rec);
    for (int i = 0, shown = 0; i <= count && shown < 6; ++i)
        if (a[i] != b[i]) {
            wsprintfA(line, " [%d] %08x/%08x", i, a[i], b[i]);
            log(line);
            ++shown;
        }
    log("\r\n");
}

// ---- setup ---------------------------------------------------------------------------------

HRESULT(WINAPI* real_create)(void*, u32, void**, void*);

void open_files(const char* spec) {
    const bool rec = __builtin_memcmp(spec, "record:", 7) == 0;
    const bool rep = __builtin_memcmp(spec, "replay:", 7) == 0;
    if (!rec && !rep) return;
    g_log = CreateFileA("pxrec.log", 0x40000000 /* GENERIC_WRITE */, 1, nullptr, 2 /* CREATE_ALWAYS */, 0x80, nullptr);
    const char* path = spec + 7;
    char line[400];
    if (rec) {
        g_rec = CreateFileA(path, 0x40000000, 1, nullptr, 2, 0x80, nullptr);
        if (g_rec == kInvalid) return log("cannot create the recording\r\n");
        put(&kMagic, 4);
        g_mode = M_RECORD;
        wsprintfA(line, "recording to %s\r\n", path);
        return log(line);
    }
    const HANDLE f = CreateFileA(path, 0x80000000 /* GENERIC_READ */, 1, nullptr, 3 /* OPEN_EXISTING */, 0x80, nullptr);
    if (f == kInvalid) return log("cannot open the recording\r\n");
    g_data_size = GetFileSize(f, nullptr);
    g_data = static_cast<u8*>(VirtualAlloc(nullptr, g_data_size + 16, 0x3000, 0x04));
    u32 n = 0;
    ReadFile(f, g_data, g_data_size, &n, nullptr);
    CloseHandle(f);
    if (n != g_data_size || g_data_size < 4 || __builtin_memcmp(g_data, &kMagic, 4)) return log("not a pxrec recording\r\n");
    for (u32& c : g_cursor) c = 4;
    g_mode = M_REPLAY;
    wsprintfA(line, "replaying %s (%u bytes)\r\n", path, g_data_size);
    log(line);
}

void setup() {
    g_main_thread = GetCurrentThreadId();  // static imports load on the main thread
    char sys[260];
    const u32 n = GetSystemDirectoryA(sys, 240);
    __builtin_memcpy(sys + n, "\\dinput.dll", 12);
    void* real = LoadLibraryA(sys);
    real_create = reinterpret_cast<decltype(real_create)>(real ? GetProcAddress(real, "DirectInputCreateA") : nullptr);
    char spec[300];
    const u32 len = GetEnvironmentVariableA("PXREC", spec, sizeof spec);
    if (!len || len >= sizeof spec) return;
    open_files(spec);
    if (g_mode == M_OFF) return;
    real_qpc = reinterpret_cast<decltype(real_qpc)>(patch_import("kernel32.dll", "QueryPerformanceCounter", reinterpret_cast<void*>(&hook_qpc)));
    real_qpf = reinterpret_cast<decltype(real_qpf)>(patch_import("kernel32.dll", "QueryPerformanceFrequency", reinterpret_cast<void*>(&hook_qpf)));
    real_tick = reinterpret_cast<decltype(real_tick)>(patch_import("kernel32.dll", "GetTickCount", reinterpret_cast<void*>(&hook_tick)));
    real_time = reinterpret_cast<decltype(real_time)>(patch_import("msvcrt.dll", "time", reinterpret_cast<void*>(&hook_time)));
    real_srand = reinterpret_cast<decltype(real_srand)>(patch_import("msvcrt.dll", "srand", reinterpret_cast<void*>(&hook_srand)));
    real_euler = reinterpret_cast<decltype(real_euler)>(patch_import("Cc.dll", "?EulerODE@CcODE@@QAEXM@Z", reinterpret_cast<void*>(&hook_euler)));
    char line[200];
    wsprintfA(line, "patched: qpc %d qpf %d tick %d time %d srand %d EulerODE %d\r\n", real_qpc != nullptr, real_qpf != nullptr,
              real_tick != nullptr, real_time != nullptr, real_srand != nullptr, real_euler != nullptr);
    log(line);
    char script[300];
    const u32 sl = GetEnvironmentVariableA("PXSCRIPT", script, sizeof script);
    if (g_mode == M_RECORD && sl && sl < sizeof script) load_script(script);
}

void finish() {
    char line[160];
    if (g_mode == M_RECORD) {
        flush_rec();
        CloseHandle(g_rec);
        log("recording closed\r\n");
    } else if (g_mode == M_REPLAY) {
        wsprintfA(line, "replay: %u steps compared, %u differ\r\n", g_ode_steps, g_ode_mismatches);
        log(line);
    }
    if (g_log != kInvalid) CloseHandle(g_log);
}

}  // namespace

extern "C" {
BOOL WINAPI DllMainCRTStartup(void*, u32 reason, void*) {
    if (reason == 1) setup();
    else if (reason == 0) finish();
    return 1;
}
// The only DINPUT.dll export Pickup.exe imports.
HRESULT WINAPI DirectInputCreateA(void* inst, u32 version, void** out, void* outer) {
    if (!real_create) return (HRESULT)0x80004005;  // E_FAIL
    const HRESULT r = real_create(inst, version, out, outer);
    if (r >= 0 && out && *out && g_mode != M_OFF) {
        void* o3 = nullptr;
        patch_slot(*static_cast<void***>(*out), 3, reinterpret_cast<void*>(&hook_create_device), &o3);
        if (o3) real_create_device = reinterpret_cast<decltype(real_create_device)>(o3);
    }
    return r;
}
}
