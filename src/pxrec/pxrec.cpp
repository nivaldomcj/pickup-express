// pxrec: a DINPUT.dll proxy that records, or replays, everything that makes a
// PickUp Express session non-deterministic, and logs the physics bodies'
// states (docs/dev/replay.md). Put DINPUT.dll beside Pickup.exe (C:\PickupRec);
// the game loads it before the system's, and this one forwards to the real
// DirectInput in the system directory.
//
// PXREC=record:<file>   record the session to <file>
// PXREC=replay:<file>   feed <file> back, and compare the bodies' states with it
// PXREC unset            pass everything through (and log nothing)
// PXDBG=1                the exe's OutputDebugStringA lines (the game's log) into pxrec.log
// PXDSLOG=1              every DirectSound, MCI and mixer call into pxds.log (docs/game/sound.md, cd-music.md)
// PXNETLOG=1             every Winsock call into pxnet.log (any thread, timed) and every
//                        message between the game and its network links into pxlink.log
//                        (docs/game/network-protocol.md, docs/dev/replay.md)
// PXNETDROP=<percent>    (with PXNETLOG=1) throw away that share of the datagrams this
//                        machine receives, chosen by a fixed generator, each logged in
//                        pxnet.log: packet loss for the links' resends (7.2.6)
// PXFRAMES=1             (the original) a line per frame: steps, rand calls, the
//                        game's frame delta, package timer and clock (4.12)
// PXLIVE=1               (with replay) go on live when the recording's input ends
//                        (by default the replay ends there: WM_CLOSE to the game)
// PXSCRIPT=<file>        (with record) also inject scripted keyboard input:
//                        lines "<frame> down|up|tap <DIK code, hex>" or "<frame>
//                        win" (a test aid: wins the race in progress; recorded,
//                        and a replay applies it at the same vehicle update),
//                        frame = the count of the keyboard's GetDeviceData calls
//                        (one per game frame); '#' starts a comment
// PXSNAP=<n>             (with record) snapshot the first n vehicle updates: the
//                        car before and after, and what the update reads or
//                        writes outside it (docs/game/vehicle.md)
// PXSNAP=events:<n>      the same for the first n updates with an event (an
//                        object touched, refuelling, a teleport)
// PXRESTART=<n>          (with record) the n-th vehicle update restarts its car
//                        (no-contact timer set just under its limit first)
//
// What is recorded, in call order (the game's main thread only; other threads
// get the real values):
//   QueryPerformanceCounter / QueryPerformanceFrequency / GetTickCount (kernel32),
//   time and srand (msvcrt), every IDirectInputDevice::GetDeviceData and
//   GetDeviceState result (devices numbered in creation order), and after every
//   CcODE::EulerODE (Cc.dll), the body's state array; in the original also every
//   IDirectSoundBuffer::GetStatus and buffer creation (a sound's lifetime decides
//   rand calls: 4.12), every MCI and mixer result (6.3), and every message the
//   network links hand the game (7.2: replayed without the network), and every WM_CHAR
//   (typed text: names, chat, cheat words; 7.2.3). Clock, seed and input
//   are patched in Pickup.exe's import table and the devices' vtables; nothing
//   on disk changes. A replay reports the first step whose state differs in
//   pxrec.log; when the recording runs out, the game goes on live.
//
// The originals: the PT-BR Pickup.exe, PUE1's PickUp.exe (10.4.2) and PUE2's Pickup2.exe
// (10.5.2), each with its own addresses (kReleases, picked by the PE time stamp and the
// image size); any other is left alone.
// Our own Pickup.exe (src/pickup) works too: it exports pux_pxrec, where its car
// vtable is, which pxrec hooks instead of the original's 0x43dbb0, and (version 2,
// 7.4) its network links' vtables; its imports are hooked by name (Winsock, which
// the original imports by ordinal, included). The AI stack thunks and PXGAME are for
// the original only.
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
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(i64*);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(i64*);
__declspec(dllimport) u32 WINAPI GetLastError();
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char*, u32, u32, void*, u32, u32, HANDLE);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, const void*, u32, u32*, void*);
__declspec(dllimport) BOOL WINAPI ReadFile(HANDLE, void*, u32, u32*, void*);
__declspec(dllimport) u32 WINAPI GetFileSize(HANDLE, u32*);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) BOOL WINAPI FlushFileBuffers(HANDLE);
__declspec(dllimport) u32 WINAPI GetEnvironmentVariableA(const char*, char*, u32);
__declspec(dllimport) BOOL WINAPI IsBadReadPtr(const void*, u32);
__declspec(dllimport) BOOL WINAPI EnumThreadWindows(u32, BOOL(WINAPI*)(void*, long), long);
__declspec(dllimport) BOOL WINAPI PostMessageA(void*, u32, u32, long);
__declspec(dllimport) int __cdecl wsprintfA(char*, const char*, ...);
int _fltused = 0;
void* __cdecl memset(void*, int, u32);
// The AI think thunks' targets and their C entry point (below).
void* g_real_think[4];
void __cdecl ai_extra(unsigned int* slot, int cls);
void think_thunk_0();
void think_thunk_1();
void think_thunk_2();
void think_thunk_3();
}
#define THINK_THUNK(N)                                                            \
    __asm__(".globl _think_thunk_" #N "\n_think_thunk_" #N ":\n"                  \
            "  push ecx\n"                                                         \
            "  push " #N "\n"                                                      \
            "  lea eax, [esp + 16]\n" /* the dword above the only argument */      \
            "  push eax\n"                                                         \
            "  call _ai_extra\n"                                                   \
            "  add esp, 8\n"                                                       \
            "  pop ecx\n"                                                          \
            "  jmp dword ptr [_g_real_think + " #N " * 4]\n");
THINK_THUNK(0)
THINK_THUNK(1)
THINK_THUNK(2)
THINK_THUNK(3)

namespace {

// ---- the release (10.4.2, 10.5.2) ------------------------------------------------------------
// The original programs pxrec knows, told apart by the time stamp and the image size in the
// PE header: where each keeps what pxrec hooks, and the game object's fields pxrec reads,
// which move between them (docs/original/pue1-exe.md and pue2-exe.md, "What pxrec needs").
// Every other field pxrec reads (the car, its control block +0x104..+0x133, the players,
// the level, the bodies) and every object's size but the game's are the same in all three.
// Our own exe (src/pickup) is PT-BR's, its hooks by name and pux_pxrec.
struct Release {
    const char* name;
    u32 stamp, image_size;  // PE header: TimeDateStamp, OptionalHeader.SizeOfImage
    // import slots: DirectSoundCreate (dsound #1), PeekMessageA, mciSendCommandA, the mixer's
    // GetControlDetailsA, GetLineControlsA, GetLineInfoA, SetControlDetails
    u32 ds_create, peek, mci, mixer_get, mixer_controls, mixer_line, mixer_set;
    // WSOCK32 by ordinal: bind, setsockopt, socket, WSAStartup, sendto, closesocket,
    // recvfrom, inet_ntoa, inet_addr, gethostbyname, gethostbyaddr
    u32 winsock[11];
    u32 links[4];   // vftables: UdpHost, UdpClient, IpxHost, IpxClient
    u32 ai[4];      // vftables: ThunderRaceAI, DemoAI, DeliveryAI, FormulaAI
    u32 package;    // PackageBody's vftable (objects of 0x120 bytes)
    u32 vehicle;    // Vehicle's vftable (0x1250 bytes; slot 2 the update)
    u32 msg_free;   // a network message: free its payload and clear it
    u32 alloc;      // the exe's operator new
    u32 tick_qpc;   // the frame tick's QueryPerformanceCounter call returns here
    u32 game;       // the global holding the game object
    u32 gears;      // the gear table (16 bytes)
    // the game object's fields (PT-BR's offsets in the names and comments): the game's
    // +0x1228 (logged with PXDBG), the player list +0x1230, +0x12b0, the local player
    // +0x12dc, +0x12e0 (PUE1 moved these five); the state +0x294 (3 = a race), the game
    // mode +0x2a0, +0x2a4 (PXDBG), the frame delta +0x10e8, the race clock +0x1110 (64-bit),
    // the package timer +0x1140, +0x116c, +0x1170, +0x1174 (PXDBG), the race's laps +0x1178
    // (PUE1 kept these ten in place, PUE2 moved them too)
    u32 g_1228, g_players, g_12b0, g_me, g_12e0;
    u32 g_state, g_mode, g_2a4, g_dt, g_clock, g_pkg_timer, g_116c, g_1170, g_1174, g_laps;
};
const Release kReleases[] = {
    {"PT-BR (Pickup.exe, 2002-10-15)", 0x3dac4dcb, 0x50000,
     0x43d2a4, 0x43d414, 0x43d424, 0x43d428, 0x43d42c, 0x43d430, 0x43d434,
     {0x43d440, 0x43d444, 0x43d44c, 0x43d450, 0x43d454, 0x43d458, 0x43d45c, 0x43d460, 0x43d464, 0x43d468, 0x43d46c},
     {0x43d4ec, 0x43d504, 0x43d4a0, 0x43d4b8}, {0x43d650, 0x43d6cc, 0x43d6f8, 0x43d76c}, 0x43da68, 0x43dbb0,
     0x401010, 0x43c9b6, 0x41cec4, 0x44db60, 0x443a20,
     0x1228, 0x1230, 0x12b0, 0x12dc, 0x12e0,
     0x294, 0x2a0, 0x2a4, 0x10e8, 0x1110, 0x1140, 0x116c, 0x1170, 0x1174, 0x1178},
    {"PUE1, Swedish (PickUp.exe, 2000-04-06)", 0x38ec94f9, 0x45000,
     0x43c2a0, 0x43c3fc, 0x43c418, 0x43c408, 0x43c410, 0x43c414, 0x43c40c,
     {0x43c424, 0x43c428, 0x43c430, 0x43c434, 0x43c438, 0x43c43c, 0x43c440, 0x43c444, 0x43c448, 0x43c44c, 0x43c450},
     {0x43c4cc, 0x43c4e4, 0x43c480, 0x43c498}, {0x43c630, 0x43c6ac, 0x43c6d8, 0x43c74c}, 0x43ca40, 0x43cb84,
     0x401010, 0x43b956, 0x41c7a4, 0x442a54, 0x442560,
     0x1220, 0x1228, 0x12a0, 0x12d0, 0x12d4,
     0x294, 0x2a0, 0x2a4, 0x10e8, 0x1110, 0x1140, 0x116c, 0x1170, 0x1174, 0x1178},
    // tools/re/variant_pxrec.py (docs/original/pue2-exe.md, "What pxrec needs")
    {"PUE2, English/Swedish (Pickup2.exe, 2001-10-24)", 0x3bd68527, 0x45000,
     0x43c2a0, 0x43c410, 0x43c41c, 0x43c420, 0x43c424, 0x43c428, 0x43c42c,
     {0x43c438, 0x43c43c, 0x43c444, 0x43c448, 0x43c44c, 0x43c450, 0x43c454, 0x43c458, 0x43c45c, 0x43c460, 0x43c464},
     {0x43c4e4, 0x43c4fc, 0x43c498, 0x43c4b0}, {0x43c648, 0x43c6c4, 0x43c6f0, 0x43c764}, 0x43ca58, 0x43cba0,
     0x401010, 0x43b3d6, 0x41c494, 0x442cf8, 0x4427f4,
     0x121c, 0x1224, 0x1298, 0x12c4, 0x12c8,
     0x288, 0x294, 0x298, 0x10e0, 0x1108, 0x1138, 0x1164, 0x1168, 0x116c, 0x1170},
};
const Release* g_rel = &kReleases[0];
u32 exe_pe(u32 off) {  // a dword of the exe's PE header
    const u8* image = reinterpret_cast<const u8*>(0x400000);
    return *reinterpret_cast<const u32*>(image + *reinterpret_cast<const u32*>(image + 0x3c) + off);
}
u32 exe_stamp() { return exe_pe(8); }
u32 exe_image_size() { return exe_pe(0x18 + 56); }
// The original in this process; nullptr for one pxrec does not know.
const Release* find_release() {
    const u32 t = exe_stamp(), size = exe_image_size();
    for (const Release& r : kReleases)
        if (r.stamp == t && r.image_size == size) return &r;
    return nullptr;
}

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
// Staging (PXSNAP=events): records go to a side buffer until the update is
// known to be worth keeping (vehicle snapshots).
u8* g_stage;
u32 g_stage_used, g_stage_size;
bool g_staging;
void put(const void* p, u32 n) {
    if (g_rec == kInvalid) return;
    if (g_staging) {
        if (g_stage_used + n <= g_stage_size) __builtin_memcpy(g_stage + g_stage_used, p, n);
        g_stage_used += n;  // past the end: dropped below
        return;
    }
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
enum Type : u8 { R_QPC = 1, R_QPF, R_TICK, R_TIME, R_SRAND, R_DIDATA, R_DISTATE, R_ODE, R_DEVICE, R_FORCE, R_VEHIN, R_RAND, R_AIEXTRA,
                 R_VEHPRE, R_VEHPOST, R_MEM, R_ROOMS, R_WIN, R_DSSTATUS, R_DSCREATE, R_MCI, R_MIXER, R_NETRECV, R_NETSEND, R_WMCHAR };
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
u32 g_cursor[32];
bool g_ended[32];
u32 g_ode_steps, g_ode_mismatches, g_forces, g_force_mismatches;
u32 g_steps_total;  // the physics steps in either mode (PXFRAMES)

// The end of the recorded input ends a replay (unless PXLIVE=1): the game's
// windows get WM_CLOSE, which the game takes as a quit (0x42c8f0), so it
// leaves as if closed and the summary is written. Without it a replay whose
// race went another way (the AI's decisions are not replayed exactly) would
// run on with no input for ever: the recording's way-out keys arrive at other
// screens. The replay compares only until then anyway.
bool g_live;
BOOL WINAPI close_window(void* w, long) {
    PostMessageA(w, 0x10, 0, 0);  // WM_CLOSE
    return 1;
}
void end_replay() {
    log("the recording's input ended: the replay ends (PXLIVE=1 to go on live)\r\n");
    EnumThreadWindows(g_main_thread, &close_window, 0);
}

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
        if ((t == R_DIDATA || t == R_DISTATE) && !g_live) end_replay();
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
// Replaces module's (default Pickup.exe) import dll!name with hook; returns the original.
void* patch_import(const char* dll, const char* name, void* hook, const char* module = nullptr) {
    u8* base = static_cast<u8*>(GetModuleHandleA(module));
    if (!base) return nullptr;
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

// ---- the DirectSound call log (PXDSLOG=1, 5.2) ----------------------------------------------
// Every DirectSound call of the game's main thread, one line each into pxds.log:
// the keyboard poll it came in (the frame), the object (ds, p the primary
// buffer, b<n> the n-th other buffer, 3b<n> its 3D interface, l the listener),
// the method, its arguments (floats as hex; pointers by what they point to)
// and its result. Two runs of one recording (the original alone, and with our
// sound engine substituted, PXGAME) must log the same lines: docs/game/sound.md.
// Opt-in: without it no other method is hooked.
bool g_dslog_on;
HANDLE g_dslog = kInvalid;
char g_dsbuf[1 << 16];
u32 g_dsused, g_polls;  // g_polls: the keyboard's GetDeviceData calls (main thread)
void ds_flush() {
    if (g_dslog == kInvalid || !g_dsused) return;
    u32 w;
    WriteFile(g_dslog, g_dsbuf, g_dsused, &w, nullptr);
    g_dsused = 0;
}
void ds_put(const char* text) {
    u32 n = 0;
    while (text[n]) ++n;
    if (g_dsused + n > sizeof g_dsbuf) ds_flush();
    __builtin_memcpy(g_dsbuf + g_dsused, text, n);
    g_dsused += n;
}
enum DsKind : u8 { K_DS, K_BUF, K_3DB, K_LIS };
struct DsObj {
    void* p;
    u8 kind, primary;
    u32 n;
};
DsObj g_dsobjs[8192];
u32 g_ndsobjs, g_nbufs;
const DsObj* ds_find(void* p) {
    for (u32 i = g_ndsobjs; i-- > 0;)
        if (g_dsobjs[i].p == p) return &g_dsobjs[i];
    return nullptr;
}
void ds_add(void* p, u8 kind, u8 primary, u32 n) {
    if (g_ndsobjs < 8192) g_dsobjs[g_ndsobjs++] = {p, kind, primary, n};
}
void ds_name(void* p, char* out) {
    const DsObj* o = ds_find(p);
    if (!o) return (void)wsprintfA(out, "?");
    if (o->kind == K_DS) return (void)wsprintfA(out, "ds");
    if (o->kind == K_LIS) return (void)wsprintfA(out, "l");
    if (o->primary) return (void)wsprintfA(out, o->kind == K_3DB ? "3p" : "p");
    wsprintfA(out, o->kind == K_3DB ? "3b%u" : "b%u", o->n);
}
// "<poll> <object> <method>" then the caller's text, " = <result>".
void ds_line(void* self, const char* method, const char* args, HRESULT r) {
    char name[16], line[400];
    ds_name(self, name);
    wsprintfA(line, "%u %s %s%s = %x\r\n", g_polls, name, method, args, r);
    ds_put(line);
}
struct DsMethod {
    u8 kind, slot, nargs;
    const char* name;
};
constexpr DsMethod kDsMethods[] = {
    {K_DS, 2, 0, "Release"},           {K_DS, 4, 1, "GetCaps"},
    {K_DS, 6, 2, "SetCooperativeLevel"}, {K_DS, 9, 1, "SetSpeakerConfig"},
    {K_BUF, 0, 2, "QueryInterface"},   {K_BUF, 2, 0, "Release"},
    {K_BUF, 4, 2, "GetCurrentPosition"}, {K_BUF, 11, 7, "Lock"},
    {K_BUF, 12, 3, "Play"},            {K_BUF, 13, 1, "SetCurrentPosition"},
    {K_BUF, 14, 1, "SetFormat"},       {K_BUF, 15, 1, "SetVolume"},
    {K_BUF, 16, 1, "SetPan"},          {K_BUF, 17, 1, "SetFrequency"},
    {K_BUF, 18, 0, "Stop"},            {K_BUF, 19, 4, "Unlock"},
    {K_BUF, 20, 0, "Restore"},         {K_3DB, 2, 0, "Release"},
    {K_3DB, 16, 2, "SetMaxDistance"},  {K_3DB, 17, 2, "SetMinDistance"},
    {K_3DB, 18, 2, "SetMode"},         {K_3DB, 19, 4, "SetPosition"},
    {K_3DB, 20, 4, "SetVelocity"},     {K_LIS, 2, 0, "Release"},
    {K_LIS, 11, 2, "SetDistanceFactor"}, {K_LIS, 12, 2, "SetDopplerFactor"},
    {K_LIS, 13, 7, "SetOrientation"},  {K_LIS, 14, 4, "SetPosition"},
    {K_LIS, 15, 2, "SetRolloffFactor"}, {K_LIS, 16, 4, "SetVelocity"},
    {K_LIS, 17, 0, "CommitDeferredSettings"},
};
constexpr u32 kNDsMethods = sizeof kDsMethods / sizeof kDsMethods[0];
struct DsVt {
    void** vt;
    u8 kind;
    void* orig[32];
};
DsVt g_dsvts[16];
void patch_kind(void* obj, u8 kind);
HRESULT ds_call(u32 e, void* self, u32* a) {
    const DsMethod& m = kDsMethods[e];
    void** vt = *static_cast<void***>(self);
    void* f = nullptr;
    for (const DsVt& v : g_dsvts)
        if (v.vt == vt && v.kind == m.kind) f = v.orig[m.slot];
    if (!f) return 0x80004005;  // E_FAIL: cannot happen (only patched vtables lead here)
    using F0 = HRESULT(WINAPI*)(void*);
    using F1 = HRESULT(WINAPI*)(void*, u32);
    using F2 = HRESULT(WINAPI*)(void*, u32, u32);
    using F3 = HRESULT(WINAPI*)(void*, u32, u32, u32);
    using F4 = HRESULT(WINAPI*)(void*, u32, u32, u32, u32);
    using F7 = HRESULT(WINAPI*)(void*, u32, u32, u32, u32, u32, u32, u32);
    HRESULT r = 0;
    switch (m.nargs) {
    case 0: r = reinterpret_cast<F0>(f)(self); break;
    case 1: r = reinterpret_cast<F1>(f)(self, a[0]); break;
    case 2: r = reinterpret_cast<F2>(f)(self, a[0], a[1]); break;
    case 3: r = reinterpret_cast<F3>(f)(self, a[0], a[1], a[2]); break;
    case 4: r = reinterpret_cast<F4>(f)(self, a[0], a[1], a[2], a[3]); break;
    default: r = reinterpret_cast<F7>(f)(self, a[0], a[1], a[2], a[3], a[4], a[5], a[6]); break;
    }
    if (!main_thread()) return r;
    char args[200] = "";
    const u32* p0 = reinterpret_cast<const u32*>(a ? a[0] : 0);
    if (m.kind == K_BUF && m.slot == 0) {  // QueryInterface: the IID's first dword; the new interface
        const u32 iid = p0 ? p0[0] : 0;
        wsprintfA(args, " %08x", iid);
        if (r >= 0 && a[1]) {
            void* q = *reinterpret_cast<void**>(a[1]);
            const DsObj* o = ds_find(self);
            const u8 kind = iid == 0x279afa84u ? K_LIS : K_3DB;
            ds_add(q, kind, o ? o->primary : 0, o ? o->n : 0);
            patch_kind(q, kind);
        }
    } else if (m.kind == K_DS && m.slot == 6) {
        wsprintfA(args, " %u", a[1]);  // the level (not the window)
    } else if (m.kind == K_DS && m.slot == 4) {
    } else if (m.kind == K_BUF && m.slot == 14) {  // SetFormat: tag, channels, rate, bits
        const u8* w = reinterpret_cast<const u8*>(a[0]);
        wsprintfA(args, " %u %u %u %u", *reinterpret_cast<const unsigned short*>(w), *reinterpret_cast<const unsigned short*>(w + 2),
                  *reinterpret_cast<const u32*>(w + 4), *reinterpret_cast<const unsigned short*>(w + 14));
    } else if (m.kind == K_BUF && m.slot == 11) {  // Lock: offset, bytes, flags; the two sizes given
        const u32* n1 = reinterpret_cast<const u32*>(a[3]);
        const u32* n2 = reinterpret_cast<const u32*>(a[5]);
        wsprintfA(args, " %u %u %x -> %u %u", a[0], a[1], a[6], n1 ? *n1 : 0, n2 ? *n2 : 0);
    } else if (m.kind == K_BUF && m.slot == 19) {  // Unlock: the two sizes
        wsprintfA(args, " %u %u", a[1], a[3]);
    } else if (m.kind == K_BUF && m.slot == 4) {  // GetCurrentPosition: the play cursor (real time)
        wsprintfA(args, " -> %u", p0 ? *p0 : 0);
    } else {
        char* o = args;
        for (u32 i = 0; i < m.nargs; ++i) o += wsprintfA(o, " %x", a[i]);
    }
    if (g_dslog_on) ds_line(self, m.name, args, r);
    return r;
}
template <u32 E> HRESULT WINAPI ds_t0(void* s) { return ds_call(E, s, nullptr); }
template <u32 E> HRESULT WINAPI ds_t1(void* s, u32 a0) { u32 a[1] = {a0}; return ds_call(E, s, a); }
template <u32 E> HRESULT WINAPI ds_t2(void* s, u32 a0, u32 a1) { u32 a[2] = {a0, a1}; return ds_call(E, s, a); }
template <u32 E> HRESULT WINAPI ds_t3(void* s, u32 a0, u32 a1, u32 a2) { u32 a[3] = {a0, a1, a2}; return ds_call(E, s, a); }
template <u32 E> HRESULT WINAPI ds_t4(void* s, u32 a0, u32 a1, u32 a2, u32 a3) {
    u32 a[4] = {a0, a1, a2, a3};
    return ds_call(E, s, a);
}
template <u32 E> HRESULT WINAPI ds_t7(void* s, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6) {
    u32 a[7] = {a0, a1, a2, a3, a4, a5, a6};
    return ds_call(E, s, a);
}
template <u32 E>
constexpr void* ds_thunk() {
    constexpr u8 n = kDsMethods[E].nargs;
    if constexpr (n == 0) return reinterpret_cast<void*>(&ds_t0<E>);
    else if constexpr (n == 1) return reinterpret_cast<void*>(&ds_t1<E>);
    else if constexpr (n == 2) return reinterpret_cast<void*>(&ds_t2<E>);
    else if constexpr (n == 3) return reinterpret_cast<void*>(&ds_t3<E>);
    else if constexpr (n == 4) return reinterpret_cast<void*>(&ds_t4<E>);
    else return reinterpret_cast<void*>(&ds_t7<E>);
}
#define PX_T(i) ds_thunk<i>()
void* const kDsThunks[kNDsMethods] = {PX_T(0),  PX_T(1),  PX_T(2),  PX_T(3),  PX_T(4),  PX_T(5),  PX_T(6),  PX_T(7),
                                      PX_T(8),  PX_T(9),  PX_T(10), PX_T(11), PX_T(12), PX_T(13), PX_T(14), PX_T(15),
                                      PX_T(16), PX_T(17), PX_T(18), PX_T(19), PX_T(20), PX_T(21), PX_T(22), PX_T(23),
                                      PX_T(24), PX_T(25), PX_T(26), PX_T(27), PX_T(28), PX_T(29), PX_T(30)};
#undef PX_T
static_assert(kNDsMethods == 31);
// Every logged method of that kind of interface, once per vtable.
void patch_kind(void* obj, u8 kind) {
    if (!g_dslog_on || !obj) return;
    void** vt = *static_cast<void***>(obj);
    for (const DsVt& v : g_dsvts)
        if (v.vt == vt && v.kind == kind) return;
    for (DsVt& v : g_dsvts) {
        if (v.vt) continue;
        v.vt = vt, v.kind = kind;
        for (u32 e = 0; e < kNDsMethods; ++e) {
            if (kDsMethods[e].kind != kind) continue;
            void* o = nullptr;
            patch_slot(vt, kDsMethods[e].slot, kDsThunks[e], &o);
            if (o) v.orig[kDsMethods[e].slot] = o;
        }
        return;
    }
}

// ---- DirectSound buffers' status (4.12) ---------------------------------------------------
// Every frame the sound device's update (0x4088e0) deletes each buffer that
// IDirectSoundBuffer::GetStatus no longer reports playing, and a car's per-frame pass
// (0x435ee0) calls rand() only when its crash sound's buffer is gone (0x408850): the
// number of rand calls followed the real playback time, and a replay's fed-back rand
// values went to other callers (the package timer and choices). GetStatus (buffer
// vtable slot 9) is recorded (DSSTATUS: value the status, payload the HRESULT) and
// replayed. The original's DirectSoundCreate is imported by ordinal (IAT 0x43d2a4), our
// exe's by name.
using DsCreate = HRESULT(WINAPI*)(const void*, void**, void*);
using DsCreateBuffer = HRESULT(WINAPI*)(void*, const void*, void**, void*);
using DsDuplicate = HRESULT(WINAPI*)(void*, void*, void**);
using DsGetStatus = HRESULT(WINAPI*)(void*, u32*);
DsCreate real_ds_create;
DsCreateBuffer real_ds_create_buffer;
DsDuplicate real_ds_duplicate;
struct StatusSlot {
    void** vtable;
    DsGetStatus real;
};
StatusSlot g_status_slots[8];
void scrub();
u32 g_ds_status_calls, g_ds_status_changed, g_ds_creates, g_ds_create_changed;
u32 g_frame_count;  // PXFRAMES' frame number (counted when PXFRAMES is set)
HRESULT WINAPI hook_ds_status(void* self, u32* status) {
    void** vt = *static_cast<void***>(self);
    DsGetStatus real = nullptr;
    for (const StatusSlot& s : g_status_slots)
        if (s.vtable == vt) real = s.real;
    if (!real) return 0x80004005;  // E_FAIL: cannot happen (only patched vtables lead here)
    HRESULT r = real(self, status);
    if (!main_thread() || g_mode == M_OFF) return r;
    if (g_mode == M_RECORD) {
        record(R_DSSTATUS, 0, status ? *status : 0, &r, 4);
    } else if (const Header* h = next(R_DSSTATUS)) {
        ++g_ds_status_calls;
        if (status && *status != h->value && ++g_ds_status_changed <= 10) {
            char line[120];
            wsprintfA(line, "sound status %u (frame %u): %x, recorded %x\r\n", g_ds_status_calls, g_frame_count, *status, h->value);
            log(line);
        }
        if (status) *status = h->value;
        __builtin_memcpy(&r, payload(h), 4);
    }
    if (g_dslog_on) {
        char args[24];
        wsprintfA(args, " -> %x", status ? *status : 0);
        ds_line(self, "GetStatus", args, r);
    }
    scrub();
    return r;
}
// A buffer's creation (CreateSoundBuffer, DuplicateSoundBuffer): its HRESULT recorded
// (DSCREATE, value the HRESULT); a replay logs the ones that differ and, where the
// recording failed, fails too (the new buffer released).
HRESULT created(HRESULT r, void** out) {
    if (!main_thread() || g_mode == M_OFF) return r;
    if (g_mode == M_RECORD) {
        record(R_DSCREATE, 0, (u32)r, nullptr, 0);
    } else if (const Header* h = next(R_DSCREATE)) {
        ++g_ds_creates;
        if ((u32)r != h->value) {
            if (++g_ds_create_changed <= 10) {
                char line[120];
                wsprintfA(line, "sound buffer %u (frame %u): created %x, recorded %x\r\n", g_ds_creates, g_frame_count, (u32)r, h->value);
                log(line);
            }
            if (int(h->value) < 0 && r >= 0 && out && *out) {
                using Release = u32(WINAPI*)(void*);
                reinterpret_cast<Release>((*static_cast<void***>(*out))[2])(*out);
                *out = nullptr;
                r = (HRESULT)h->value;
            }
        }
    }
    return r;
}
void hook_buffer(void* buffer) {
    void** vt = *static_cast<void***>(buffer);
    for (StatusSlot& s : g_status_slots) {
        if (s.vtable == vt) return;
        if (!s.vtable) {
            void* o = nullptr;
            patch_slot(vt, 9, reinterpret_cast<void*>(&hook_ds_status), &o);
            s.vtable = vt, s.real = reinterpret_cast<DsGetStatus>(o);
            return;
        }
    }
}
// A new buffer named and its methods hooked (PXDSLOG), and its creation logged.
void ds_created(void* self, const char* method, const char* args, HRESULT r, void** out, u8 primary) {
    if (!g_dslog_on || !main_thread()) return;
    char line[200];
    if (r >= 0 && out && *out) {
        ds_add(*out, K_BUF, primary, primary ? 0 : ++g_nbufs);
        patch_kind(*out, K_BUF);
        char name[16];
        ds_name(*out, name);
        wsprintfA(line, "%s -> %s", args, name);
    } else {
        wsprintfA(line, "%s", args);
    }
    ds_line(self, method, line, r);
}
HRESULT WINAPI hook_ds_create_buffer(void* self, const void* desc, void** out, void* outer) {
    HRESULT r = real_ds_create_buffer(self, desc, out, outer);
    if (r >= 0 && out && *out) hook_buffer(*out);
    r = created(r, out);
    const u32* d = static_cast<const u32*>(desc);
    char args[64];
    wsprintfA(args, " %x %x %u", d[0], d[1], d[2]);  // size, flags, bytes
    ds_created(self, "CreateSoundBuffer", args, r, out, (d[1] & 1) != 0);
    return r;
}
HRESULT WINAPI hook_ds_duplicate(void* self, void* original, void** out) {
    HRESULT r = real_ds_duplicate(self, original, out);
    if (r >= 0 && out && *out) hook_buffer(*out);
    r = created(r, out);
    char args[32] = " ";
    ds_name(original, args + 1);
    ds_created(self, "DuplicateSoundBuffer", args, r, out, 0);
    return r;
}
HRESULT WINAPI hook_ds_create(const void* guid, void** out, void* outer) {
    const HRESULT r = real_ds_create(guid, out, outer);
    if (g_dslog_on && main_thread()) {
        if (r >= 0 && out && *out) ds_add(*out, K_DS, 0, 0), patch_kind(*out, K_DS);
        char line[64];
        wsprintfA(line, "%u DirectSoundCreate = %x\r\n", g_polls, r);
        ds_put(line);
    }
    if (r >= 0 && out && *out) {
        void** vt = *static_cast<void***>(*out);
        void* o = nullptr;
        patch_slot(vt, 3, reinterpret_cast<void*>(&hook_ds_create_buffer), &o);
        if (o) real_ds_create_buffer = reinterpret_cast<DsCreateBuffer>(o), o = nullptr;
        patch_slot(vt, 5, reinterpret_cast<void*>(&hook_ds_duplicate), &o);
        if (o) real_ds_duplicate = reinterpret_cast<DsDuplicate>(o);
    }
    return r;
}
void patch_dsound() {
    void** slot = reinterpret_cast<void**>(g_rel->ds_create);
    u32 old;
    VirtualProtect(slot, 4, 0x04, &old);
    real_ds_create = reinterpret_cast<DsCreate>(*slot);
    *slot = reinterpret_cast<void*>(&hook_ds_create);
    VirtualProtect(slot, 4, old, &old);
}

// ---- CD music: MCI and the mixer (6.3) ----------------------------------------------------
// The game's mciSendCommandA and mixer calls (WINMM; the original's import slots
// 0x43d424..0x43d434, our exe's imports by name). Recorded: every call's result (MCI: value the result, payload
// MCI_STATUS's dwReturn; MIXER: dev the call, value the result, payload the control's
// value for mixerGetControlDetailsA). Replayed: the real call is made (the music plays),
// then the result and the value read are the recorded ones, so the game's choices (a
// track restarted when MCI says it stopped, the pause's saved position, the volume bar)
// follow the recording, not where the real disc is. With PXDSLOG=1 each call is also a
// line of pxds.log.
using MciSend = u32(WINAPI*)(u32, u32, u32, u32*);
using MixerCall = u32(WINAPI*)(u32, u32*, u32);
MciSend real_mci;
MixerCall real_mixer_get, real_mixer_controls, real_mixer_line, real_mixer_set;
u32 g_mci_calls, g_mci_changed, g_mixer_calls, g_mixer_changed;
enum MixerKind : u8 { MX_GET = 1, MX_CONTROLS, MX_LINE, MX_SET };
// The result r and the value *out (if any) recorded, or replaced by the recording's.
void cd_reply(Type t, u8 kind, u32& r, u32* out, u32& calls, u32& changed, const char* what) {
    if (!main_thread() || g_mode == M_OFF) return;
    if (g_mode == M_RECORD) {
        record(t, kind, r, out, out ? 4 : 0);
        return;
    }
    const Header* h = next(t);
    if (!h) return;
    ++calls;
    u32 v = out ? *out : 0;
    if (out && h->size == 4) __builtin_memcpy(&v, payload(h), 4);
    if ((h->value != r || h->dev != kind || (out && v != *out)) && ++changed <= 10) {
        char line[160];
        wsprintfA(line, "%s %u (poll %u): %x -> %x, recorded %x -> %x (call %u, recorded %u)\r\n", what, calls, g_polls, r,
                  out ? *out : 0, h->value, v, kind, h->dev);
        log(line);
    }
    r = h->value;
    if (out) *out = v;
}
const char* mci_name(u32 msg) {
    switch (msg) {
    case 0x803: return "OPEN";
    case 0x804: return "CLOSE";
    case 0x806: return "PLAY";
    case 0x808: return "STOP";
    case 0x80d: return "SET";
    case 0x814: return "STATUS";
    default: return "?";
    }
}
u32 WINAPI hook_mci(u32 dev, u32 msg, u32 flags, u32* p) {
    u32 r = real_mci(dev, msg, flags, p);
    cd_reply(R_MCI, 0, r, msg == 0x814 && p ? &p[1] : nullptr, g_mci_calls, g_mci_changed, "mci");
    if (g_dslog_on && main_thread()) {
        char args[160] = "", *o = args;
        if (msg == 0x803 && p && (flags & 0x2000)) {  // MCI_OPEN_TYPE: the type's name, then the device id
            o += wsprintfA(o, " %s", reinterpret_cast<const char*>(p[2]));
            if (r == 0) wsprintfA(o, " -> %u", p[1]);
        } else if (msg == 0x80d && p && (flags & 0x400)) {
            wsprintfA(o, " format %u", p[1]);
        } else if (msg == 0x814 && p) {  // the item (and track), the value returned
            o += wsprintfA(o, " item %u", p[2]);
            if (flags & 0x10) o += wsprintfA(o, " track %u", p[3]);
            wsprintfA(o, " -> %x", p[1]);
        } else if (msg == 0x806 && p) {  // from / to (TMSF), notify (the window's handle varies: not logged)
            if (flags & 0x4) o += wsprintfA(o, " from %x", p[1]);
            if (flags & 0x8) o += wsprintfA(o, " to %x", p[2]);
            if (flags & 0x1) wsprintfA(o, " notify");
        }
        char line[260];
        wsprintfA(line, "%u mci %x %s %x%s = %x\r\n", g_polls, dev, mci_name(msg), flags, args, r);
        ds_put(line);
    }
    return r;
}
// MIXERCONTROLDETAILS: +4 the control, +0x14 the value's address (one channel, 4 bytes).
u32 WINAPI hook_mixer_get(u32 mixer, u32* d, u32 flags) {
    u32 r = real_mixer_get(mixer, d, flags);
    u32* value = d ? reinterpret_cast<u32*>(d[5]) : nullptr;
    cd_reply(R_MIXER, MX_GET, r, value, g_mixer_calls, g_mixer_changed, "mixer");
    if (g_dslog_on && main_thread()) {
        char line[120];
        wsprintfA(line, "%u mixer GetControlDetails %x control %x = %x -> %x\r\n", g_polls, flags, d ? d[1] : 0, r, value ? *value : 0);
        ds_put(line);
    }
    return r;
}
u32 WINAPI hook_mixer_set(u32 mixer, u32* d, u32 flags) {
    u32 r = real_mixer_set(mixer, d, flags);
    const u32* value = d ? reinterpret_cast<const u32*>(d[5]) : nullptr;
    cd_reply(R_MIXER, MX_SET, r, nullptr, g_mixer_calls, g_mixer_changed, "mixer");
    if (g_dslog_on && main_thread()) {
        char line[120];
        wsprintfA(line, "%u mixer SetControlDetails %x control %x %x = %x\r\n", g_polls, flags, d ? d[1] : 0, value ? *value : 0, r);
        ds_put(line);
    }
    return r;
}
// MIXERLINEA: +0xc the line, +0x18 the component type.
u32 WINAPI hook_mixer_line(u32 mixer, u32* l, u32 flags) {
    u32 r = real_mixer_line(mixer, l, flags);
    cd_reply(R_MIXER, MX_LINE, r, nullptr, g_mixer_calls, g_mixer_changed, "mixer");
    if (g_dslog_on && main_thread()) {
        char line[120];
        wsprintfA(line, "%u mixer GetLineInfo %x type %x = %x -> line %x\r\n", g_polls, flags, l ? l[6] : 0, r, l ? l[3] : 0);
        ds_put(line);
    }
    return r;
}
// MIXERLINECONTROLSA: +4 the line, +8 the control type, +0x14 the controls (MIXERCONTROLA: +4 its id).
u32 WINAPI hook_mixer_controls(u32 mixer, u32* c, u32 flags) {
    u32 r = real_mixer_controls(mixer, c, flags);
    cd_reply(R_MIXER, MX_CONTROLS, r, nullptr, g_mixer_calls, g_mixer_changed, "mixer");
    if (g_dslog_on && main_thread()) {
        const u32* ctl = c ? reinterpret_cast<const u32*>(c[5]) : nullptr;
        char line[140];
        wsprintfA(line, "%u mixer GetLineControls %x line %x type %x = %x -> control %x\r\n", g_polls, flags, c ? c[1] : 0,
                  c ? c[2] : 0, r, ctl ? ctl[1] : 0);
        ds_put(line);
    }
    return r;
}
void* swap_slot(u32 address, void* hook) {
    void** slot = reinterpret_cast<void**>(address);
    u32 old;
    VirtualProtect(slot, 4, 0x04, &old);
    void* real = *slot;
    *slot = hook;
    VirtualProtect(slot, 4, old, &old);
    return real;
}
void patch_winmm() {
    real_mci = reinterpret_cast<MciSend>(swap_slot(g_rel->mci, reinterpret_cast<void*>(&hook_mci)));
    real_mixer_get = reinterpret_cast<MixerCall>(swap_slot(g_rel->mixer_get, reinterpret_cast<void*>(&hook_mixer_get)));
    real_mixer_controls = reinterpret_cast<MixerCall>(swap_slot(g_rel->mixer_controls, reinterpret_cast<void*>(&hook_mixer_controls)));
    real_mixer_line = reinterpret_cast<MixerCall>(swap_slot(g_rel->mixer_line, reinterpret_cast<void*>(&hook_mixer_line)));
    real_mixer_set = reinterpret_cast<MixerCall>(swap_slot(g_rel->mixer_set, reinterpret_cast<void*>(&hook_mixer_set)));
}

// Our own Pickup.exe (src/pickup) exports pux_pxrec: where it keeps what pxrec hooks in
// the original at fixed addresses.
struct PuxExe {  // src/pickup/entry.cpp
    u32 version;
    void* const* vehicle;
    // Version 2 (7.4): the links' vtables (UdpHost, UdpClient, IpxHost, IpxClient), the
    // message free (the original's 0x401010) and the allocator of its payload (0x43c9b6).
    void* const* links[4];
    void(__cdecl* msg_free)(void*);
    void*(__cdecl* alloc)(u32);
};
const PuxExe* our_exe() {
    const PuxExe* p = reinterpret_cast<const PuxExe*>(GetProcAddress(GetModuleHandleA(nullptr), "pux_pxrec"));
    return p && (p->version == 1 || p->version == 2) ? p : nullptr;
}


// ---- the network (7.2) --------------------------------------------------------------------
// The original's four network links (docs/game/network-protocol.md): UdpHost (game +0x10b0,
// vtable 0x43d4ec), UdpClient (+0x10b4, 0x43d504), IpxHost (+0x10b8, 0x43d4a0) and
// IpxClient (+0x10bc, 0x43d4b8), numbered 0-3 here. Their threads talk to the sockets; the
// game sees the network only through slot 0, the message a link hands it (the 0x14-byte
// message: +0 type, +4 size, +8 payload, +0xc reliable, +0xd peer id). Recorded: every
// slot 0 call of the main thread (R_NETRECV: dev the link, value the result, payload the
// type, size, flag, peer and the bytes). Replayed: the real slot 0 is not called, the
// recorded message is handed over instead (its payload made with the exe's operator new;
// the previous one freed by 0x401010 first, as the real slot does), so a recorded side
// replays without the other machine. Slot 1 (the game sending) runs for real in both
// modes; its messages are recorded (R_NETSEND) and a replay compares them.
// PXNETLOG=1: pxnet.log, every Winsock call of Pickup.exe (any thread; ms since the first
// call, the thread, the call, the addresses, datagrams decoded), and pxlink.log, every
// slot 0 and slot 1 message of the main thread by poll (the frame), for diffing two runs.
struct NetMsg {  // the record's payload header
    u32 type, size;
    u8 flag;
    u32 peer;
} __attribute__((packed));
using LinkCall = u32(__fastcall*)(void*, void*, u8*);
LinkCall g_real_recv[4], g_real_send[4];
// Inside a link's slot 0 or 1 (main thread): the links read the clock for their resends and
// timeouts there, and a replay skips slot 0 (and a replayed client is not connected, so slot 1
// returns before its clock read), so those reads get the real clock in both modes, unrecorded:
// they time only the network, whose effect on the game is recorded.
u32 g_in_link;
u32 link_call(LinkCall f, void* self, void* edx, u8* msg) {
    ++g_in_link;
    const u32 r = f(self, edx, msg);
    --g_in_link;
    return r;
}
u32 g_net_recv, g_net_recv_msgs, g_net_recv_other, g_net_send, g_net_send_differ;
bool g_netlog_on;
HANDLE g_netlog = kInvalid, g_linklog = kInvalid;
char g_linkbuf[1 << 16];
u32 g_linkused;
void link_flush() {
    if (g_linklog == kInvalid || !g_linkused) return;
    u32 w;
    WriteFile(g_linklog, g_linkbuf, g_linkused, &w, nullptr);
    g_linkused = 0;
}
void link_put(const char* text, u32 n) {
    if (g_linkused + n > sizeof g_linkbuf) link_flush();
    if (n > sizeof g_linkbuf) return;
    __builtin_memcpy(g_linkbuf + g_linkused, text, n);
    g_linkused += n;
}
// Hex of n bytes into out (2n characters, no NUL).
char* hex(char* out, const u8* p, u32 n) {
    static const char d[] = "0123456789abcdef";
    for (u32 i = 0; i < n; ++i) *out++ = d[p[i] >> 4], *out++ = d[p[i] & 15];
    return out;
}
char g_linkline[0x1000];
void link_line(const char* what, int link, const u8* msg, u32 extra) {
    const u8* data = *reinterpret_cast<u8* const*>(msg + 8);
    const u32 size = *reinterpret_cast<const u32*>(msg + 4);
    u32 peer;
    __builtin_memcpy(&peer, msg + 0xd, 4);
    char* o = g_linkline + wsprintfA(g_linkline, "%u L%d %s %x %x %u %x = %x:", g_polls, link, what, *reinterpret_cast<const u32*>(msg),
                                     size, msg[0xc], peer, extra);
    if (data && size <= 0x400) *o++ = ' ', o = hex(o, data, size);
    *o++ = '\r', *o++ = '\n';
    link_put(g_linkline, u32(o - g_linkline));
}
// The message as a record payload: NetMsg then the bytes (n: its size).
u8 g_netrec[sizeof(NetMsg) + 0x400];
u32 net_payload(const u8* msg) {
    NetMsg m;
    m.type = *reinterpret_cast<const u32*>(msg);
    m.size = *reinterpret_cast<const u32*>(msg + 4);
    m.flag = msg[0xc];
    __builtin_memcpy(&m.peer, msg + 0xd, 4);
    const u8* data = *reinterpret_cast<u8* const*>(msg + 8);
    const u32 n = data && m.size <= 0x400 ? m.size : 0;
    __builtin_memcpy(g_netrec, &m, sizeof m);
    if (n) __builtin_memcpy(g_netrec + sizeof m, data, n);
    return sizeof m + n;
}
template <int L>
u32 __fastcall hook_link_recv(void* self, void* edx, u8* msg) {
    if (!main_thread() || g_mode == M_OFF) return g_real_recv[L](self, edx, msg);
    u32 r;
    if (g_mode == M_REPLAY) {
        const Header* h = next(R_NETRECV);
        if (!h) return link_call(g_real_recv[L], self, edx, msg);  // past the recording: live
        ++g_net_recv;
        if (h->dev != L && ++g_net_recv_other <= 10) {
            char line[120];
            wsprintfA(line, "net: poll %u, link %d read where the recording read link %d\r\n", g_polls, L, (int)h->dev);
            log(line);
        }
        r = h->value;
        if (r & 0xff) {
            ++g_net_recv_msgs;
            NetMsg m;
            __builtin_memcpy(&m, payload(h), sizeof m);
            // The previous payload freed, fields cleared (0x401010); the new one from the exe's
            // operator new (0x43c9b6). Our exe's own (pux_pxrec version 2).
            const PuxExe* ours = our_exe();
            if (ours) ours->msg_free(msg);
            else reinterpret_cast<void(__fastcall*)(u8*)>(g_rel->msg_free)(msg);
            u8* data = nullptr;
            const u32 n = h->size - sizeof m;
            if (n) {
                data = static_cast<u8*>(ours ? ours->alloc(n) : reinterpret_cast<void*(__cdecl*)(u32)>(g_rel->alloc)(n));
                __builtin_memcpy(data, payload(h) + sizeof m, n);
            }
            *reinterpret_cast<u32*>(msg) = m.type;
            *reinterpret_cast<u32*>(msg + 4) = m.size;
            *reinterpret_cast<u8**>(msg + 8) = data;
            msg[0xc] = m.flag;
            __builtin_memcpy(msg + 0xd, &m.peer, 4);
        }
    } else {
        r = link_call(g_real_recv[L], self, edx, msg);
        ++g_net_recv;
        if (r & 0xff) ++g_net_recv_msgs;
        record(R_NETRECV, u8(L), r & 0xff, g_netrec, (r & 0xff) ? net_payload(msg) : 0);
    }
    if (g_netlog_on && (r & 0xff)) link_line("recv", L, msg, r & 0xff);
    return r;
}
template <int L>
u32 __fastcall hook_link_send(void* self, void* edx, u8* msg) {
    if (!main_thread() || g_mode == M_OFF) return g_real_send[L](self, edx, msg);
    const u32 r = link_call(g_real_send[L], self, edx, msg);
    ++g_net_send;
    const u32 n = net_payload(msg);
    if (g_mode == M_RECORD) {
        record(R_NETSEND, u8(L), r & 0xff, g_netrec, n);
    } else if (const Header* h = next(R_NETSEND)) {
        // The bytes that differ, counted from the message's start (its 13-byte header off):
        // messages carry stack leftovers (the player info's string tails, docs/game/network-protocol.md),
        // so a difference there is not the game's.
        u32 first = 0xffffffffu, count = 0;
        if (h->size == n)
            for (u32 k = sizeof(NetMsg); k < n; ++k)
                if (payload(h)[k] != g_netrec[k]) count += 1, first = first == 0xffffffffu ? k - sizeof(NetMsg) : first;
        const bool header_same = h->dev == L && h->size == n && !__builtin_memcmp(payload(h), g_netrec, sizeof(NetMsg));
        if ((!header_same || count) && ++g_net_send_differ <= 10) {
            char line[200];
            if (header_same)
                wsprintfA(line, "net: send %u (poll %u, link %d, type %x size %u): %u bytes differ, the first at +%x\r\n", g_net_send, g_polls,
                          L, *reinterpret_cast<const u32*>(msg), *reinterpret_cast<const u32*>(msg + 4), count, first);
            else
                wsprintfA(line, "net: send %u (poll %u) differs: link %d type %x size %u, recorded link %d, %u bytes\r\n", g_net_send, g_polls, L,
                          *reinterpret_cast<const u32*>(msg), *reinterpret_cast<const u32*>(msg + 4), (int)h->dev, h->size);
            log(line);
        }
    }
    if (g_netlog_on) link_line("send", L, msg, r & 0xff);
    return r;
}

// PXNETLOG's Winsock hooks (the original's import slots 0x43d440..0x43d46c, by ordinal).
i64 g_net_t0, g_net_freq;
void net_log(char* line, char* o) {  // one WriteFile per line: appends from several threads stay whole
    *o++ = '\r', *o++ = '\n';
    u32 w;
    WriteFile(g_netlog, line, u32(o - line), &w, nullptr);
}
char* net_head(char* line, const char* call) {
    i64 now;
    QueryPerformanceCounter(&now);
    if (!g_net_t0) g_net_t0 = now;
    const double t = double(now - g_net_t0) / double(g_net_freq ? g_net_freq : 1);  // seconds (no 64-bit division helper here)
    const int secs = int(t), us = int((t - double(secs)) * 1e6);
    const u32 tid = GetCurrentThreadId();
    if (tid == g_main_thread) return line + wsprintfA(line, "%d.%06d main(%u) %s", secs, us, g_polls, call);
    return line + wsprintfA(line, "%d.%06d t%u %s", secs, us, tid, call);
}
char* net_addr(char* o, const u8* a) {  // a sockaddr: IPv4 a.b.c.d:port, IPX net:node.socket
    if (!a) return o + wsprintfA(o, " -");
    const u32 family = a[0] | a[1] << 8;
    if (family == 2) return o + wsprintfA(o, " %u.%u.%u.%u:%u", a[4], a[5], a[6], a[7], a[2] << 8 | a[3]);
    if (family == 6) {
        *o++ = ' ', o = hex(o, a + 2, 4), *o++ = ':', o = hex(o, a + 6, 6), *o++ = '.';
        return hex(o, a + 12, 2);
    }
    return o + wsprintfA(o, " family%u", family);
}
// A datagram: its messages' headers (type, sequence or size, flag), then all its bytes.
char* net_datagram(char* o, const u8* p, int len) {
    if (!p || len <= 0) return o;
    for (int at = 0, k = 0; at + 9 <= len && k < 40; ++k) {  // (a line holds 40 headers)
        u32 type, field;
        __builtin_memcpy(&type, p + at, 4);
        __builtin_memcpy(&field, p + at + 4, 4);
        const u8 flag = p[at + 8];
        o += wsprintfA(o, flag ? " [%x seq %u r]" : " [%x %u]", type, field);
        if (flag || !field) break;
        at += 9 + int(field);
    }
    *o++ = ' ';
    return hex(o, p, u32(len > 0x400 ? 0x400 : len));
}
char g_netline_main[0xf00];
// Lines of the other threads are built on their stacks: 0xf00 holds 40 headers and a 1 KB
// datagram's hex, and stays under a page (no stack probe: there is no CRT).
int(WINAPI* real_wsastartup)(u32, void*);
u32(WINAPI* real_socket)(int, int, int);
int(WINAPI* real_bind)(u32, const u8*, int);
int(WINAPI* real_setsockopt)(u32, int, int, const u8*, int);
int(WINAPI* real_sendto)(u32, const u8*, int, int, const u8*, int);
int(WINAPI* real_recvfrom)(u32, u8*, int, int, u8*, int*);
int(WINAPI* real_closesocket)(u32);
const u8*(WINAPI* real_gethostbyname)(const char*);
const u8*(WINAPI* real_gethostbyaddr)(const u8*, int, int);
u32(WINAPI* real_inet_addr)(const char*);
const char*(WINAPI* real_inet_ntoa)(u32);
#define NET_LINE(call)                                                         \
    char local[0xf00];                                                         \
    char* line = main_thread() ? g_netline_main : local;                       \
    char* o = net_head(line, call)
int WINAPI hook_wsastartup(u32 v, void* d) {
    const int r = real_wsastartup(v, d);
    NET_LINE("WSAStartup");
    net_log(line, o + wsprintfA(o, " %x = %d", v, r));
    return r;
}
u32 WINAPI hook_socket(int af, int type, int proto) {
    const u32 r = real_socket(af, type, proto);
    NET_LINE("socket");
    net_log(line, o + wsprintfA(o, " %d %d %d = %x", af, type, proto, r));
    return r;
}
int WINAPI hook_bind(u32 s, const u8* a, int len) {
    const int r = real_bind(s, a, len);
    NET_LINE("bind");
    o += wsprintfA(o, " %x", s);
    o = net_addr(o, a);
    net_log(line, o + wsprintfA(o, " = %d", r));
    return r;
}
int WINAPI hook_setsockopt(u32 s, int level, int name, const u8* v, int len) {
    const int r = real_setsockopt(s, level, name, v, len);
    NET_LINE("setsockopt");
    o += wsprintfA(o, " %x %x %x ", s, level, name);
    if (v && len > 0 && len <= 16) o = hex(o, v, u32(len));
    net_log(line, o + wsprintfA(o, " = %d", r));
    return r;
}
int WINAPI hook_sendto(u32 s, const u8* buf, int len, int flags, const u8* to, int tolen) {
    const int r = real_sendto(s, buf, len, flags, to, tolen);
    NET_LINE("sendto");
    o += wsprintfA(o, " %x", s);
    o = net_addr(o, to);
    o += wsprintfA(o, " %d = %d", len, r);
    net_log(line, net_datagram(o, buf, len));
    return r;
}
// PXNETDROP: received datagrams thrown away (a share in percent; 0: none). The choice is a
// linear congruential generator with a fixed seed, so it is the same sequence of choices
// every run (which datagrams they hit follows the timing). Only the links' receive threads
// call recvfrom; a client has two (its connect opens a second socket), which share the
// generator and the counters unlocked: a test aid, the summary is approximate.
u32 g_drop_percent, g_drop_state = 1, g_dropped, g_drop_seen;
bool drop_next() {
    g_drop_state = g_drop_state * 1103515245u + 12345u;
    return (g_drop_state >> 16) % 100 < g_drop_percent;
}
int WINAPI hook_recvfrom(u32 s, u8* buf, int len, int flags, u8* from, int* fromlen) {
    for (;;) {
        const int keep = fromlen ? *fromlen : 0;
        const int r = real_recvfrom(s, buf, len, flags, from, fromlen);
        if (r > 0) ++g_drop_seen;
        const bool drop = r > 0 && g_drop_percent && drop_next();
        NET_LINE(drop ? "recvfrom dropped" : "recvfrom");
        o += wsprintfA(o, " %x", s);
        o = net_addr(o, r >= 0 ? from : nullptr);
        o += wsprintfA(o, " = %d", r);
        net_log(line, net_datagram(o, buf, r));
        if (!drop) return r;
        ++g_dropped;
        if (fromlen) *fromlen = keep;  // recvfrom wrote the sender's length: the next call gets the buffer's again
    }
}
int WINAPI hook_closesocket(u32 s) {
    const int r = real_closesocket(s);
    NET_LINE("closesocket");
    net_log(line, o + wsprintfA(o, " %x = %d", s, r));
    return r;
}
// hostent: +0 the name, +0xc the address list.
char* net_hostent(char* o, const u8* h) {
    if (!h) return o + wsprintfA(o, " = null");
    const char* name = *reinterpret_cast<const char* const*>(h);
    const u8* const* list = *reinterpret_cast<const u8* const* const*>(h + 0xc);
    o += wsprintfA(o, " = %s", name ? name : "?");
    if (list && list[0]) o += wsprintfA(o, " %u.%u.%u.%u", list[0][0], list[0][1], list[0][2], list[0][3]);
    return o;
}
const u8* WINAPI hook_gethostbyname(const char* n) {
    const u8* r = real_gethostbyname(n);
    NET_LINE("gethostbyname");
    o += wsprintfA(o, " \"%s\"", n ? n : "");
    net_log(line, net_hostent(o, r));
    return r;
}
const u8* WINAPI hook_gethostbyaddr(const u8* a, int len, int type) {
    const u8* r = real_gethostbyaddr(a, len, type);
    NET_LINE("gethostbyaddr");
    if (a && len == 4) o += wsprintfA(o, " %u.%u.%u.%u", a[0], a[1], a[2], a[3]);
    net_log(line, net_hostent(o, r));
    return r;
}
u32 WINAPI hook_inet_addr(const char* n) {
    const u32 r = real_inet_addr(n);
    NET_LINE("inet_addr");
    net_log(line, o + wsprintfA(o, " \"%s\" = %x", n ? n : "", r));
    return r;
}
const char* WINAPI hook_inet_ntoa(u32 a) {
    const char* r = real_inet_ntoa(a);
    NET_LINE("inet_ntoa");
    net_log(line, o + wsprintfA(o, " %x = %s", a, r ? r : "null"));
    return r;
}
#undef NET_LINE
// Winsock: the original's import slots (by ordinal), or our exe's imports by name (7.4).
template <class F>
void net_hook(F& real, u32 slot, const char* name, void* hook) {
    real = reinterpret_cast<F>(our_exe() ? patch_import("wsock32.dll", name, hook) : swap_slot(slot, hook));
}
// Our exe (version 2): its own link vtables; without them (version 1) nothing is patched.
void patch_net(bool winsock) {
    void** vt[4];
    for (int k = 0; k < 4; ++k) vt[k] = reinterpret_cast<void**>(g_rel->links[k]);
    if (const PuxExe* ours = our_exe()) {
        if (ours->version < 2) return;
        for (int k = 0; k < 4; ++k) vt[k] = const_cast<void**>(ours->links[k]);
    }
    static void* const recv[4] = {reinterpret_cast<void*>(&hook_link_recv<0>), reinterpret_cast<void*>(&hook_link_recv<1>),
                                  reinterpret_cast<void*>(&hook_link_recv<2>), reinterpret_cast<void*>(&hook_link_recv<3>)};
    static void* const send[4] = {reinterpret_cast<void*>(&hook_link_send<0>), reinterpret_cast<void*>(&hook_link_send<1>),
                                  reinterpret_cast<void*>(&hook_link_send<2>), reinterpret_cast<void*>(&hook_link_send<3>)};
    for (int k = 0; k < 4; ++k) {
        void* o = nullptr;
        patch_slot(vt[k], 0, recv[k], &o);
        g_real_recv[k] = reinterpret_cast<LinkCall>(o);
        patch_slot(vt[k], 1, send[k], &o);
        g_real_send[k] = reinterpret_cast<LinkCall>(o);
    }
    if (!winsock) return;
    QueryPerformanceFrequency(&g_net_freq);
    net_hook(real_bind, g_rel->winsock[0], "bind", reinterpret_cast<void*>(&hook_bind));
    net_hook(real_setsockopt, g_rel->winsock[1], "setsockopt", reinterpret_cast<void*>(&hook_setsockopt));
    net_hook(real_socket, g_rel->winsock[2], "socket", reinterpret_cast<void*>(&hook_socket));
    net_hook(real_wsastartup, g_rel->winsock[3], "WSAStartup", reinterpret_cast<void*>(&hook_wsastartup));
    net_hook(real_sendto, g_rel->winsock[4], "sendto", reinterpret_cast<void*>(&hook_sendto));
    net_hook(real_closesocket, g_rel->winsock[5], "closesocket", reinterpret_cast<void*>(&hook_closesocket));
    net_hook(real_recvfrom, g_rel->winsock[6], "recvfrom", reinterpret_cast<void*>(&hook_recvfrom));
    net_hook(real_inet_ntoa, g_rel->winsock[7], "inet_ntoa", reinterpret_cast<void*>(&hook_inet_ntoa));
    net_hook(real_inet_addr, g_rel->winsock[8], "inet_addr", reinterpret_cast<void*>(&hook_inet_addr));
    net_hook(real_gethostbyname, g_rel->winsock[9], "gethostbyname", reinterpret_cast<void*>(&hook_gethostbyname));
    net_hook(real_gethostbyaddr, g_rel->winsock[10], "gethostbyaddr", reinterpret_cast<void*>(&hook_gethostbyaddr));
}

// ---- typed characters (7.2.3) --------------------------------------------------------------
// The game's text entry (the player's name, the chat, the cheat words) reads WM_CHAR in its
// window procedure (src/game/startup.cpp), not DirectInput, so the input records missed it
// (a chat line did not replay). Hooked: PeekMessageA (the original's import slot 0x43d414,
// our exe's by name), the main thread's message pump. Recorded: every WM_CHAR it removes
// (R_WMCHAR: value the character, payload the poll it came in). Replayed: the live WM_CHARs
// are dropped, and when the queue is empty a recorded character whose poll has come is
// handed over instead, for the game's window (the main thread's first top-level window).
using PeekMsg = BOOL(WINAPI*)(u32*, void*, u32, u32, u32);
PeekMsg real_peek;
u32 g_chars, g_chars_late;
void* g_game_wnd;
BOOL WINAPI first_window(void* w, long) {
    g_game_wnd = w;
    return 0;  // the first is enough
}
// The next R_WMCHAR record without taking it (null at the end; "recording ended" is logged once).
const Header* look_char() {
    const u32 at = g_cursor[R_WMCHAR];
    const Header* h = next(R_WMCHAR);
    g_cursor[R_WMCHAR] = at;
    return h;
}
BOOL WINAPI hook_peek(u32* m, void* wnd, u32 lo, u32 hi, u32 flags) {
    if (!main_thread() || g_mode == M_OFF || !m || !(flags & 1)) return real_peek(m, wnd, lo, hi, flags);  // PM_REMOVE only
    for (;;) {
        const BOOL r = real_peek(m, wnd, lo, hi, flags);
        if (r && m[1] == 0x102) {  // WM_CHAR
            if (g_mode == M_RECORD) {
                record(R_WMCHAR, 0, m[2], &g_polls, 4);
                ++g_chars;
                return r;
            }
            continue;  // replay: what is typed at the machine now is not the recording's
        }
        if (r || g_mode != M_REPLAY) return r;
        const Header* h = look_char();
        u32 poll = 0;
        if (h) __builtin_memcpy(&poll, payload(h), 4);
        if (!h || poll > g_polls) return r;
        next(R_WMCHAR);
        if (poll < g_polls) ++g_chars_late;
        if (!g_game_wnd) EnumThreadWindows(g_main_thread, &first_window, 0);
        for (int k = 0; k < 7; ++k) m[k] = 0;
        m[0] = reinterpret_cast<u32>(g_game_wnd);
        m[1] = 0x102;
        m[2] = h->value;
        m[3] = 1;  // the repeat count
        ++g_chars;
        return 1;
    }
}

// ---- the game's debug log (PXDBG=1) ------------------------------------------------------
// The exe's OutputDebugStringA (the game's log 0x4147e0, its keyboard log, ours
// alike), copied into pxrec.log with "dbg: ": the game's own account of a run, to
// set beside a replay's differences.
void(WINAPI* real_ods)(const char*);
bool g_dbg;  // PXDBG=1
void WINAPI hook_ods(const char* s) {
    if (s && main_thread()) {
        log("dbg: ");
        log(s);
        u32 n = 0;
        while (s[n]) ++n;
        if (!n || s[n - 1] != '\n') log("\r\n");
    }
    if (real_ods) real_ods(s);
}

// ---- clock, seed ----------------------------------------------------------------------

BOOL(WINAPI* real_qpc)(i64*);
BOOL(WINAPI* real_qpf)(i64*);
u32(WINAPI* real_tick)();
i64(__cdecl* real_time)(i64*);  // msvcrt's time() (32-bit time_t in msvcrt 6: the low half)
void(__cdecl* real_srand)(u32);
int(__cdecl* real_rand)();
u32 g_rands, g_rand_mismatches, g_rand_callers, g_rand_caller_mismatches;

u32 real_tick_now() { return real_tick ? real_tick() : 0; }

// Clears the stack below the caller, so whatever this proxy's own work left there
// (it differs between recording and replay: files written, records compared) is
// the same, zero, in both. The game reads uninitialised locals in places
// (docs/dev/replay.md, "Stack dependence"), and they must see the same leftovers.
// Six frames of just under a page each (a bigger local would need __chkstk), so
// the stack is touched page by page from the top, as Windows commits it.
__attribute__((noinline)) void scrub_pages(int n) {
    volatile u8 area[4000];
    memset(const_cast<u8*>(area), 0, sizeof area);
    if (n > 1) scrub_pages(n - 1);
    __asm__ volatile("" ::: "memory");  // not a tail call: each frame stays below the last
}
void scrub() { scrub_pages(6); }

// The clock's callers (return addresses, since 2026-12-02: QPC's payload is the value
// then the caller, GetTickCount's the caller): a replay of the original compares them,
// to find a clock call that one run makes and the other does not (4.12).
u32 g_clock_calls, g_clock_caller_mismatches;
int g_ours_clock = -1;  // 1 when callers are not comparable: our exe, or PXGAME set (the
                        // substituted functions call from pxgame.dll); also gates PXFRAMES
struct PuxExe;
const PuxExe* our_exe();
bool callers_differ_by_build() {
    char v[4];
    return our_exe() != nullptr || GetEnvironmentVariableA("PXGAME", v, sizeof v) > 0;
}
struct PuxExe;
const PuxExe* our_exe();
void check_clock_caller(const char* what, u32 caller, u32 was) {
    if (g_ours_clock < 0) g_ours_clock = callers_differ_by_build();
    if (g_ours_clock) return;
    ++g_clock_calls;
    if (was == caller || ++g_clock_caller_mismatches > 30) return;
    char line[160];
    wsprintfA(line, "%s %u (after %u steps): called from %08x, recorded from %08x\r\n", what, g_clock_calls, g_ode_steps, caller, was);
    log(line);
}
// PXFRAMES=1 (the original only): at each frame's clock tick (the QPC call that
// returns to 0x41cec4 in PT-BR), the physics steps and rand calls so far and the game's
// (0x44db60 in PT-BR) frame delta +0x10e8, package timer +0x1140 and race clock +0x1110 (low
// words, as left by the previous frame; PT-BR's offsets, g_rel the release's): a recording's
// and a replay's logs side by side.
bool g_frames;
u32 g_rand_total;
void log_frame() {
    if (g_ours_clock < 0) g_ours_clock = callers_differ_by_build();
    if (g_ours_clock) return;
    const u32 g = *reinterpret_cast<const u32*>(g_rel->game);
    char line[160];
    wsprintfA(line, "f %u: steps %u rands %u dt %d next %d clock %d\r\n", ++g_frame_count, g_steps_total, g_rand_total,
              g ? *reinterpret_cast<const int*>(g + g_rel->g_dt) : 0, g ? *reinterpret_cast<const int*>(g + g_rel->g_pkg_timer) : 0,
              g ? *reinterpret_cast<const int*>(g + g_rel->g_clock) : 0);
    log(line);
}
BOOL hook_qpc_impl(i64* v, u32 caller) {
    const BOOL r = real_qpc(v);
    if (!main_thread() || g_in_link) return r;
    if (g_mode == M_RECORD) {
        u32 rec[3];
        __builtin_memcpy(rec, v, 8);
        rec[2] = caller;
        record(R_QPC, 0, (u32)r, rec, 12);
    } else if (const Header* h = next(R_QPC)) {
        __builtin_memcpy(v, payload(h), 8);
        if (h->size >= 12) check_clock_caller("qpc", caller, *reinterpret_cast<const u32*>(payload(h) + 8));
    }
    if (g_frames && caller == g_rel->tick_qpc) log_frame();
    return r;
}
BOOL WINAPI hook_qpc(i64* v) {
    const auto r = hook_qpc_impl(v, reinterpret_cast<u32>(__builtin_return_address(0)));
    scrub();
    return r;
}
BOOL hook_qpf_impl(i64* v) {
    const BOOL r = real_qpf(v);
    if (!main_thread() || g_in_link) return r;
    if (g_mode == M_RECORD) record(R_QPF, 0, (u32)r, v, 8);
    else if (const Header* h = next(R_QPF)) __builtin_memcpy(v, payload(h), 8);
    return r;
}
BOOL WINAPI hook_qpf(i64* v) {
    const auto r = hook_qpf_impl(v);
    scrub();
    return r;
}
u32 hook_tick_impl(u32 caller) {
    u32 r = real_tick();
    if (!main_thread() || g_in_link) return r;
    if (g_mode == M_RECORD) {
        record(R_TICK, 0, r, &caller, 4);
    } else if (const Header* h = next(R_TICK)) {
        r = h->value;
        if (h->size >= 4) check_clock_caller("tick", caller, *reinterpret_cast<const u32*>(payload(h)));
    }
    return r;
}
u32 WINAPI hook_tick() {
    const auto r = hook_tick_impl(reinterpret_cast<u32>(__builtin_return_address(0)));
    scrub();
    return r;
}
u32 hook_time_impl(u32* t) {
    u32 r = (u32)real_time(nullptr);
    if (main_thread()) {
        if (g_mode == M_RECORD) record(R_TIME, 0, r, nullptr, 0);
        else if (const Header* h = next(R_TIME)) r = h->value;
    }
    if (t) *t = r;
    return r;
}
u32 __cdecl hook_time(u32* t) {
    const auto r = hook_time_impl(t);
    scrub();
    return r;
}
void hook_srand_impl(u32 seed) {
    if (main_thread()) {
        if (g_mode == M_RECORD) record(R_SRAND, 0, seed, nullptr, 0);
        else if (const Header* h = next(R_SRAND)) seed = h->value;
    }
    real_srand(seed);
}
void __cdecl hook_srand(u32 seed) {
    hook_srand_impl(seed);
    scrub();
}

// ---- scripted keyboard input ----------------------------------------------------------

struct Key {
    u32 frame;
    u8 kind;  // 0 down, 1 up, 2 tap (down now, up next frame), 3 win (no key)
    u8 dik;
};
Key g_script[4096];
u32 g_nscript, g_next_key, g_kbd_frames;
void* g_keyboard;  // the GUID_SysKeyboard device
bool g_win_pending;  // a script's "win" (record mode), applied by the next vehicle update
u32 g_win_count;     // main-thread vehicle updates so far (below)
u32 g_win_count_at_poll;  // ... at the previous keyboard poll
u32 g_win_last_update_poll = ~0u;  // the last keyboard poll that followed a vehicle update
// (Replay) the count of vehicle updates at which the recording's next win (R_WIN,
// value: that count) is applied: 0 for none.
u32 g_win_at;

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
        const u8 kind = *p == 'd' ? 0 : *p == 'u' ? 1 : *p == 'w' ? 3 : 2;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
        while (*p == ' ' || *p == '\t') ++p;
        const u8 dik = kind == 3 ? 0 : (u8)parse_hex(p);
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
    // Racing: a vehicle update within the last 64 polls. Not just since the previous poll:
    // PUE1 polls 190-1,000 times a second against 100 physics steps, so most of its race
    // polls follow none and a win fell on one of those (champ1, 2026-12-07); PT-BR polls
    // about 36 times a second, one step or more before each.
    if (g_win_count != g_win_count_at_poll) g_win_last_update_poll = frame;
    g_win_count_at_poll = g_win_count;
    const bool racing = g_win_last_update_poll != ~0u && frame - g_win_last_update_poll <= 64;
    while (g_next_key < g_nscript && g_script[g_next_key].frame <= frame) {
        const Key& k = g_script[g_next_key];
        if (k.kind == 3) {  // win: at the next vehicle update (hook_vupdate), if racing
            // Only while a race runs (a vehicle update in the last 64 polls): a win
            // kept from the menus would land on the next race's first frame, where no
            // car has moved, all tie at the best efficiency and an AI car places first.
            if (racing) g_win_pending = true;
            else log("win: not in a race (dropped)\r\n");
            ++g_next_key;
            continue;
        }
        if (!data || elem < 16 || *inout >= room) return;  // no room: next frame
        u32* e = reinterpret_cast<u32*>(static_cast<u8*>(data) + *inout * elem);
        e[0] = k.dik;                   // dwOfs: the DIK code
        e[1] = k.kind == 1 ? 0 : 0x80;  // dwData: up, or down (also a tap's first half)
        e[2] = real_tick_now();         // dwTimeStamp
        e[3] = 0x50580000u + g_next_key;  // dwSequence (ours)
        ++*inout;
        ++g_next_key;
    }
}

// msvcrt rand, as Pickup.exe calls it (the AI uses it): recorded with its caller (the
// return address, a 4-byte payload since 2026-12-02); a replay compares what rand gives
// now with the recording (to find what else draws from it) and, in the original, the
// caller (to find a call that one run makes and the other does not: 4.12), then
// returns the recorded value.
int g_is_ours = -1;  // callers_differ_by_build(), once
int rand_impl(u32 caller) {
    int r = real_rand();
    if (!main_thread() || g_mode == M_OFF) return r;
    ++g_rand_total;
    if (g_mode == M_RECORD) {
        record(R_RAND, 0, (u32)r, &caller, 4);
    } else if (const Header* h = next(R_RAND)) {
        ++g_rands;
        char line[160];
        if ((u32)r != h->value && ++g_rand_mismatches <= 10) {
            wsprintfA(line, "rand %u (after %u steps): %d, recorded %d\r\n", g_rands, g_ode_steps, r, (int)h->value);
            log(line);
        }
        if (g_is_ours < 0) g_is_ours = callers_differ_by_build();
        if (h->size >= 4 && !g_is_ours) {
            const u32 was = *reinterpret_cast<const u32*>(payload(h));
            ++g_rand_callers;
            if (was != caller && ++g_rand_caller_mismatches <= 30) {
                wsprintfA(line, "rand %u (after %u steps): called from %08x, recorded from %08x\r\n", g_rands, g_ode_steps, caller, was);
                log(line);
            }
        }
        r = (int)h->value;
    }
    return r;
}
int __cdecl hook_rand() {
    const int r = rand_impl(reinterpret_cast<u32>(__builtin_return_address(0)));
    scrub();
    return r;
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

HRESULT hook_get_state_impl(void* self, u32 size, void* data) {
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
HRESULT WINAPI hook_get_state(void* self, u32 size, void* data) {
    const auto r = hook_get_state_impl(self, size, data);
    scrub();
    return r;
}
// DIDEVICEOBJECTDATA is 16 bytes (offset, data, timestamp, sequence).
HRESULT hook_get_data_impl(void* self, u32 elem, void* data, u32* inout, u32 flags) {
    const u32 room = inout ? *inout : 0;
    HRESULT r = real_get_data(self, elem, data, inout, flags);
    if (!main_thread() || g_mode == M_OFF || !inout) return r;
    if (self == g_keyboard) ++g_polls;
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
HRESULT WINAPI hook_get_data(void* self, u32 elem, void* data, u32* inout, u32 flags) {
    const auto r = hook_get_data_impl(self, elem, data, inout, flags);
    scrub();
    return r;
}
// The devices' set-up calls, logged with their results (IDirectInputDeviceA slots
// 6 SetProperty, 7 Acquire, 11 SetDataFormat, 13 SetCooperativeLevel): a device
// that does not open stops the game at start-up without a message.
HRESULT(WINAPI* real_set_property)(void*, const void*, const void*);
HRESULT(WINAPI* real_acquire)(void*);
HRESULT(WINAPI* real_set_format)(void*, const void*);
HRESULT(WINAPI* real_set_level)(void*, void*, u32);
void log_call(const char* what, void* dev, HRESULT r) {
    char line[100];
    wsprintfA(line, "device %d %s: %08x\r\n", device_index(dev), what, (u32)r);
    log(line);
}
HRESULT WINAPI hook_set_property(void* d, const void* guid, const void* p) {
    const HRESULT r = real_set_property(d, guid, p);
    log_call("SetProperty", d, r);
    return r;
}
HRESULT WINAPI hook_acquire(void* d) {
    const HRESULT r = real_acquire(d);
    if (r < 0) log_call("Acquire", d, r);  // also called every frame
    return r;
}
HRESULT WINAPI hook_set_format(void* d, const void* f) {
    const HRESULT r = real_set_format(d, f);
    log_call("SetDataFormat", d, r);
    return r;
}
HRESULT WINAPI hook_set_level(void* d, void* w, u32 level) {
    const HRESULT r = real_set_level(d, w, level);
    log_call("SetCooperativeLevel", d, r);
    return r;
}
HRESULT WINAPI hook_create_device(void* self, const Guid* guid, void** out, void* outer) {
    const HRESULT r = real_create_device(self, guid, out, outer);
    log_call("CreateDevice", out ? *out : nullptr, r);
    if (r >= 0 && out && *out) {
        void** vt = *static_cast<void***>(*out);
        void* o = nullptr;
        patch_slot(vt, 6, reinterpret_cast<void*>(&hook_set_property), &o);
        if (o) real_set_property = reinterpret_cast<decltype(real_set_property)>(o), o = nullptr;
        patch_slot(vt, 7, reinterpret_cast<void*>(&hook_acquire), &o);
        if (o) real_acquire = reinterpret_cast<decltype(real_acquire)>(o), o = nullptr;
        patch_slot(vt, 11, reinterpret_cast<void*>(&hook_set_format), &o);
        if (o) real_set_format = reinterpret_cast<decltype(real_set_format)>(o), o = nullptr;
        patch_slot(vt, 13, reinterpret_cast<void*>(&hook_set_level), &o);
        if (o) real_set_level = reinterpret_cast<decltype(real_set_level)>(o);
    }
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

void hook_euler_impl(void* self, void* edx, float dt) {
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
        ++g_steps_total;
        return;
    }
    ++g_steps_total;
    const Header* h = next(R_ODE);
    if (!h) return;
    ++g_ode_steps;
    if (h->size == (u32)(count + 1) * 4 && !__builtin_memcmp(payload(h), rec, h->size)) return;
    if (++g_ode_mismatches > 20) return;
    char line[256];
    wsprintfA(line, "step %u (after %u forces): body %08x (recorded %08x) differs:", g_ode_steps, g_forces, reinterpret_cast<u32>(self), h->value);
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
void __fastcall hook_euler(void* self, void* edx, float dt) {
    hook_euler_impl(self, edx, dt);
    scrub();
}

// ---- forces --------------------------------------------------------------------------------
// CcRigidBody::ApplyForce / ApplyImpulse (vector, point, local flag) and
// StaticCollision (point, normal, restitution): recorded with their arguments, so
// a replay finds the first force that differs, before it reaches a state.

void(__fastcall* real_force)(void*, void*, const float*, const float*, int);
void(__fastcall* real_impulse)(void*, void*, const float*, const float*, int);
void(__fastcall* real_static)(void*, void*, const float*, const float*, float);

void force_event(u32 kind, void* body, const float* a, const float* b, u32 last) {
    if (!main_thread() || g_mode == M_OFF) return;
    u32 rec[8] = {kind};
    __builtin_memcpy(rec + 1, a, 12);
    __builtin_memcpy(rec + 4, b, 12);
    rec[7] = last;
    if (g_mode == M_RECORD) return record(R_FORCE, 0, reinterpret_cast<u32>(body), rec, sizeof rec);
    const Header* h = next(R_FORCE);
    if (!h) return;
    ++g_forces;
    if (!__builtin_memcmp(payload(h), rec, sizeof rec)) return;
    if (++g_force_mismatches > 20) return;
    char line[256];
    wsprintfA(line, "force %u (after %u steps): kind %u body %08x (recorded %08x) differs:", g_forces, g_ode_steps, kind,
              reinterpret_cast<u32>(body), h->value);
    log(line);
    const u32* x = reinterpret_cast<const u32*>(payload(h));
    for (int i = 0; i < 8; ++i)
        if (x[i] != rec[i]) wsprintfA(line, " [%d] %08x/%08x", i, x[i], rec[i]), log(line);
    log("\r\n");
}
void hook_force_impl(void* self, void* edx, const float* f, const float* p, int local) {
    force_event(1, self, f, p, (u32)local);
    real_force(self, edx, f, p, local);
}
void __fastcall hook_force(void* self, void* edx, const float* f, const float* p, int local) {
    hook_force_impl(self, edx, f, p, local);
    scrub();
}
void hook_impulse_impl(void* self, void* edx, const float* f, const float* p, int local) {
    force_event(2, self, f, p, (u32)local);
    real_impulse(self, edx, f, p, local);
}
void __fastcall hook_impulse(void* self, void* edx, const float* f, const float* p, int local) {
    hook_impulse_impl(self, edx, f, p, local);
    scrub();
}
void hook_static_impl(void* self, void* edx, const float* p, const float* n, float e) {
    force_event(3, self, p, n, __builtin_bit_cast(u32, e));
    real_static(self, edx, p, n, e);
}
void __fastcall hook_static(void* self, void* edx, const float* p, const float* n, float e) {
    hook_static_impl(self, edx, p, n, e);
    scrub();
}

// ---- the vehicles' controls -------------------------------------------------------------------
// Before every vehicle update (vftable 0x43dbb0 slot 2, 0x435250; this in ECX, no
// stack arguments) the control block +0x104..+0x133: throttle, brake, steering and
// the fields next to them (docs/game/vehicle.md). A replay writes the recorded block
// back before the update: the AI's decisions do not replay exactly (docs/dev/replay.md,
// "The AI does not replay"), so they are an input of the replay, like the keys.

void(__fastcall* real_vupdate)(void*, void*);
u32 g_vehin, g_vehin_mismatches;

// ---- vehicle snapshots (PXSNAP=<n>, record mode) ---------------------------------------
// For offline verification of the vehicle port (docs/game/vehicle.md, "What offline
// verification has to capture"): around each of the first n vehicle updates, the
// car (R_VEHPRE / R_VEHPOST, value = its address) and, as R_MEM records (value =
// the address, device = what it is; | 0x80 after the update), everything the update
// reads or writes outside it. Once: the room map (R_ROOMS: CcRoom*, file reference
// pairs) and the gear table.
enum MemTag : u8 { MT_WHEEL = 1, MT_OBJECT, MT_DRIVER, MT_GAME, MT_LEVEL, MT_RECORD, MT_PUMP, MT_PUMPNODE, MT_GEARS, MT_POST = 0x80 };
u32 g_snap_left;  // updates still to snapshot
bool g_snap_events;  // PXSNAP=events:<n>: keep only updates with an event
u32 g_force_restart_at, g_vupdates;  // PXRESTART=<n>: the n-th vehicle update restarts
bool g_snap_rooms_done;
u32 g_snap_records[8];  // vehicle records already written
int g_snap_nrecords;

u32 g_snap_bad;  // unreadable blocks skipped (logged)
bool readable(u32 a, u32 size) { return a && !IsBadReadPtr(reinterpret_cast<const void*>(a), size); }
void bad(const char* what, u32 a) {
    if (++g_snap_bad > 20) return;
    char line[100];
    wsprintfA(line, "snapshot: %s at %08x unreadable, skipped\r\n", what, a);
    log(line);
}
u32 rd(u32 a) {
    if (!readable(a, 4)) return bad("pointer", a), 0;
    return *reinterpret_cast<const u32*>(a);
}
void mem(u8 tag, u32 addr, u32 size) {
    if (!addr) return;
    if (!readable(addr, size)) return bad("block", addr);
    record(R_MEM, tag, addr, reinterpret_cast<const void*>(addr), size);
}
u32 object_size(u32 o) {  // by vftable: car, animated prop, the third body class
    const u32 vft = rd(o);
    return vft == g_rel->vehicle ? 0x1250 : vft == g_rel->package ? 0x120 : 0x100;
}
void snap_rooms(u32 car) {
    g_snap_rooms_done = true;
    void* cc = GetModuleHandleA("Cc.dll");
    using First = u32(__thiscall*)(u32);
    const First first = reinterpret_cast<First>(GetProcAddress(cc, "?GetFirstRoom@CcWorld@@QAEPAVCcRoom@@XZ"));
    const First next = reinterpret_cast<First>(GetProcAddress(cc, "?GetNextRoom@CcRoom@@QAEPAV1@XZ"));
    const u32 room = rd(car + 0x123c);
    const u32 world = room ? rd(room + 0x2c) : 0;
    char line[120];
    wsprintfA(line, "snapshot: rooms: car %08x room %08x world %08x, exports %d %d\r\n", car, room, world, first != nullptr, next != nullptr);
    log(line);
    if (!first || !next || !world) return;
    u32 pairs[2 * 256];
    u32 n = 0;
    for (u32 r = world; r && n < 256; r = r == world ? first(world) : next(r)) {
        const u32 entity = rd(r + 0x20);
        pairs[2 * n] = r, pairs[2 * n + 1] = entity ? rd(entity + 0x10) : 0xffffffffu;
        ++n;
    }
    record(R_ROOMS, 0, n, pairs, 8 * n);
    mem(MT_GEARS, g_rel->gears, 0x10);
    wsprintfA(line, "snapshot: %u rooms\r\n", n);
    log(line);
}
// The blocks around the car; post = after the update (only what it can change).
void snap_blocks(u32 car, bool post) {
    const u8 p = post ? MT_POST : 0;
    for (u32 w = rd(car + 0x100), k = 0; w && k < 8; w = rd(w), ++k) mem(MT_WHEEL | p, w, 0x4c);
    const u32 level = rd(car + 0x60), game = rd(car + 0x10), driver = rd(car + 0xf4);
    if (level)
        for (u32 o = rd(level + 0x188), k = 0; o && k < 256; o = rd(o + 0x58), ++k)
            if (o != car && readable(o, 0x68) && *reinterpret_cast<const u8*>(o + 0x64)) mem(MT_OBJECT | p, o, object_size(o));
    mem(MT_DRIVER | p, driver, 0x90);  // through +0x84 (docs/game/vehicle.md)
    if (game) mem(MT_GAME | p, game + g_rel->g_mode, 4), mem(MT_GAME | p, game + g_rel->g_12b0, 4), mem(MT_GAME | p, game + g_rel->g_12e0, 4);
    if (post) return;
    if (level) {
        mem(MT_LEVEL, level + 0x140, 4);
        for (u32 n = rd(level + 0x1c4), k = 0; n && k < 64; n = rd(n + 8), ++k) {
            mem(MT_PUMPNODE, n, 0x10);
            mem(MT_PUMP, rd(n + 4), 0x100);  // its CcSrtNode (position +0x84)
        }
    }
    const u32 rec = rd(car + 0xf0);
    bool seen = false;
    for (int i = 0; i < g_snap_nrecords; ++i) seen = seen || g_snap_records[i] == rec;
    if (!seen && g_snap_nrecords < 8) {  // written once, never staged (an update without an event drops its records)
        const bool staging = g_staging;
        g_staging = false;
        g_snap_records[g_snap_nrecords++] = rec, mem(MT_RECORD, rec, 0xe8);
        g_staging = staging;
    }
}

// A script's "<frame> win" (a test aid, as pux-game's `win`, docs/port/game-port.md): in a
// race (game +0x294 = 3), Delivery Express (+0x2a0 = 1): the local player's points
// (+0x12dc -> +0x48) above everyone's by 1000 and 1 s left on the clock (+0x1110),
// unless 1 s or less is left already; and, since the race's places rank fuel
// efficiency (0x405ac0: +0x54 = 10,000 - 10,000 / rate x fuel burnt / distance, ranked
// by 0x41c7a0), the player's car's fuel burnt (+0x112c) held at 0 until the race ends
// (hold_win): 10,000, the best (corrected 2026-12-02; before, a standing car won only
// while its odometer stayed 0). Formula Express (2): the player's laps (+0x5c) = the
// race's (+0x1178). The game's own code then ends the race. Players: +0x1230, next +0x4.
// (PT-BR's offsets; each release's in g_rel: PUE1 moved the local player and the player
// list, PUE2 all of these.)
u32 g_win_car;  // the car whose fuel burnt is held at 0 (Delivery Express), or 0
void hold_win(u32 car) {
    if (!g_win_car) return;
    const u32 g = rd(car + 0x10);
    if (!g || rd(g + g_rel->g_state) != 3 || rd(g + g_rel->g_mode) != 1 || *reinterpret_cast<const i64*>(g + g_rel->g_clock) > 100000) {
        g_win_car = 0;  // the race is over (a new one starts with more than 1 s)
        return;
    }
    if (car == g_win_car) *reinterpret_cast<float*>(car + 0x112c) = 0.0f;
}
void apply_win(u32 car) {
    g_win_pending = false;
    const u32 g = rd(car + 0x10);
    const u32 me = g ? rd(g + g_rel->g_me) : 0;
    if (!me || rd(g + g_rel->g_state) != 3) return log("win: not in a race\r\n");
    char line[100];
    const u32 mode = rd(g + g_rel->g_mode);
    if (mode == 1) {
        i64& clock = *reinterpret_cast<i64*>(g + g_rel->g_clock);
        if (clock <= 100000) return;
        int best = 0;
        for (u32 p = rd(g + g_rel->g_players), k = 0; p && k < 16; p = rd(p + 4), ++k)
            if (p != me && int(rd(p + 0x48)) > best) best = int(rd(p + 0x48));
        *reinterpret_cast<int*>(me + 0x48) = best + 1000;
        clock = 100000;
        g_win_car = rd(me + 0x44);
        if (g_win_car) *reinterpret_cast<float*>(g_win_car + 0x112c) = 0.0f;
        wsprintfA(line, "win: Delivery Express, %d points, 1 s left\r\n", best + 1000);
    } else if (mode == 2) {
        *reinterpret_cast<u32*>(me + 0x5c) = rd(g + g_rel->g_laps);
        wsprintfA(line, "win: Formula Express, %u laps\r\n", rd(g + g_rel->g_laps));
    } else {
        wsprintfA(line, "win: mode %u not handled\r\n", mode);
    }
    log(line);
}

// The recording's next R_WIN (without next()'s end-of-type message): its vehicle update.
u32 next_win() {
    u32& c = g_cursor[R_WIN];
    while (c + sizeof(Header) <= g_data_size) {
        const Header* h = reinterpret_cast<const Header*>(g_data + c);
        c += sizeof(Header) + h->size;
        if (h->type == R_WIN) return h->value;
    }
    return 0;
}

void hook_vupdate_impl(void* self, void* edx) {
    const u32 car = reinterpret_cast<u32>(self);
    // A win is recorded (R_WIN) and a replay applies it at the same vehicle update.
    if (main_thread() && g_mode != M_OFF) {
        ++g_win_count;
        if (g_mode == M_RECORD && g_win_pending) record(R_WIN, 0, g_win_count, nullptr, 0), apply_win(car);
        else if (g_mode == M_REPLAY && g_win_count == g_win_at) apply_win(car), g_win_at = next_win();
        hold_win(car);
    }
    // PXDBG: every 500th vehicle update, the car's scoring fields (driver points
    // +0x48, money +0x4c, race points +0x54; car fuel burnt +0x112c, odometer
    // +0x1130, tank +0x1128, packages +0xf8), to set two runs side by side.
    static u32 dbg_n;
    // PXDBG: a car's first update, the fields its constructor never writes (the heap
    // block's leftovers, src/vehicle/build.h): the skid sum +0x14c is read by the
    // car's sounds before its first wheel pass (PUE1 10.4.5, the skid sound).
    static u32 dbg_seen[64], dbg_nseen;
    if (g_dbg && main_thread()) {
        bool seen = false;
        for (u32 i = 0; i < dbg_nseen && !seen; ++i) seen = dbg_seen[i] == car;
        if (!seen) {
            if (dbg_nseen < 64) dbg_seen[dbg_nseen++] = car;
            char line[200];
            wsprintfA(line, "car %08x first update %u: 14c %08x 158 %08x 111c %08x 114c %08x\r\n", car, dbg_n, rd(car + 0x14c),
                      rd(car + 0x158), rd(car + 0x111c), rd(car + 0x114c));
            log(line);
        }
    }
    if (g_dbg && main_thread() && ++dbg_n % 500 == 0) {
        const u32 d = rd(car + 0xf4);
        char line[200];
        wsprintfA(line, "veh %u: car %08x drv %08x pts %d money %08x r %d fuel %08x odo %08x tank %08x pk %08x\r\n", dbg_n, car, d,
                  d ? int(rd(d + 0x48)) : 0, d ? rd(d + 0x4c) : 0, d ? int(rd(d + 0x54)) : 0, rd(car + 0x112c), rd(car + 0x1130),
                  rd(car + 0x1128), rd(car + 0xf8));
        log(line);
        const u32 gm = rd(car + 0x10);
        // (PT-BR's offsets in the line, the release's read: the logs compare across releases)
        wsprintfA(line, "  game: 1170 %08x 1174 %08x 2a4 %08x 116c %08x 1228 %08x\r\n", rd(gm + g_rel->g_1170), rd(gm + g_rel->g_1174),
                  rd(gm + g_rel->g_2a4), rd(gm + g_rel->g_116c), rd(gm + g_rel->g_1228));
        log(line);
        // the town's bodies (car +0x60 -> +0x188, next +0x58): position +0xc0, +0xf8
        const u32 level = rd(car + 0x60);
        for (u32 o = level ? rd(level + 0x188) : 0, k = 0; o && k < 32; o = rd(o + 0x58), ++k) {
            // The prop's type name (+0x114 -> +0x14 in PT-BR), copied a byte at a time: in PUE1
            // that pointer is not a name, and a string running into an unreadable page crashed
            // wsprintfA (the formula1 replay, 2026-12-07).
            const u32 t = rd(o) != rd(car) && readable(o + 0x114, 4) ? rd(o + 0x114) : 0;
            const u32 tn = t && readable(t + 0x14, 4) ? rd(t + 0x14) : 0;
            char name[32] = "-";
            for (u32 i = 0; tn && i + 1 < sizeof name && readable(tn + i, 1); ++i) {
                const char c = *reinterpret_cast<const char*>(tn + i);
                if (c < 0x20 || c > 0x7e) {
                    name[i] = 0;
                    break;
                }
                name[i] = c, name[i + 1] = 0;
            }
            if (!name[0]) name[0] = '-', name[1] = 0;
            wsprintfA(line, "  body %u: %08x %08x %08x f8 %08x type %s\r\n", k, rd(o + 0xc0), rd(o + 0xc4), rd(o + 0xc8), rd(o + 0xf8),
                      name);
            log(line);
        }
    }
    // PXRESTART: the no-contact timer just under its limit (500,000 ticks), so this
    // update restarts the car on the game's own path (0x42c470, the spawn choice,
    // the car's spawn slot). Before the snapshot, which then holds it.
    if (main_thread() && g_mode == M_RECORD && g_force_restart_at && ++g_vupdates == g_force_restart_at) {
        *reinterpret_cast<u32*>(car + 0x124) = 499500;
        log("forced restart: no-contact timer set to 499500\r\n");
    }
    const bool snap = main_thread() && g_mode == M_RECORD && g_snap_left;
    float pre_pos[3];
    if (snap) {
        __builtin_memcpy(pre_pos, reinterpret_cast<const u8*>(car) + 0x1190, 12);
        const bool first = !g_snap_rooms_done;
        if (first) snap_rooms(car);  // written directly, once
        if (g_snap_events) g_staging = true, g_stage_used = 0;
        record(R_VEHPRE, 0, car, self, 0x1250);
        snap_blocks(car, false);
        if (first) log("snapshot: first blocks done\r\n");
    }
    if (main_thread() && g_mode != M_OFF) {
        const u8* c = static_cast<const u8*>(self) + 0x104;
        if (g_mode == M_RECORD) {
            record(R_VEHIN, 0, reinterpret_cast<u32>(self), c, 0x30);
        } else if (const Header* h = next(R_VEHIN)) {
            ++g_vehin;
            const bool differs = __builtin_memcmp(payload(h), c, 0x30) != 0;
            if (differs && ++g_vehin_mismatches <= 20) {
                char line[200];
                wsprintfA(line, "controls %u (after %u steps, %u forces): vehicle %08x (recorded %08x) differs (written back):", g_vehin, g_ode_steps,
                          g_forces, reinterpret_cast<u32>(self), h->value);
                log(line);
                const u32* x = reinterpret_cast<const u32*>(payload(h));
                const u32* y = reinterpret_cast<const u32*>(c);
                for (int i = 0; i < 12; ++i)
                    if (x[i] != y[i]) wsprintfA(line, " [+%x] %08x/%08x", 0x104 + 4 * i, x[i], y[i]), log(line);
                log("\r\n");
            }
            if (differs) __builtin_memcpy(static_cast<u8*>(self) + 0x104, payload(h), 0x30);  // the recorded controls
        }
    }
    real_vupdate(self, edx);
    if (snap) {
        record(R_VEHPOST, 0, car, self, 0x1250);
        snap_blocks(car, true);
        if (!g_snap_events) {
            --g_snap_left;
        } else {
            // An event: touched an object (car-car, package, boost: +0x15c), refuelling
            // (+0x15e), or a jump of the body (a restart's teleport).
            g_staging = false;
            const u8* c = reinterpret_cast<const u8*>(car);
            float post_pos[3];
            __builtin_memcpy(post_pos, c + 0x1190, 12);
            float d2 = 0;
            for (int i = 0; i < 3; ++i) d2 += (post_pos[i] - pre_pos[i]) * (post_pos[i] - pre_pos[i]);
            const bool event = c[0x15c] || c[0x15e] || d2 > 25.0f;
            if (event && g_stage_used <= g_stage_size) {
                put(g_stage, g_stage_used);
                --g_snap_left;
            }
        }
    }
}
void __fastcall hook_vupdate(void* self, void* edx) {
    hook_vupdate_impl(self, edx);
    scrub();
}

// ---- zeroed allocations (PXZERO=1) --------------------------------------------------------------
// operator new (Pickup.exe and Cc.dll) and malloc (Cc.dll) return zeroed memory, so
// a read of memory the game never wrote gives 0 in every run instead of whatever
// the heap held before (docs/dev/replay.md, "Heap dependence").

void*(__cdecl* real_new_exe)(u32);
void*(__cdecl* real_new_cc)(u32);
void*(__cdecl* real_malloc_cc)(u32);
void* __cdecl zero_new_exe(u32 n) {
    void* p = real_new_exe(n);
    if (p) memset(p, 0, n);
    return p;
}
void* __cdecl zero_new_cc(u32 n) {
    void* p = real_new_cc(n);
    if (p) memset(p, 0, n);
    return p;
}
void* __cdecl zero_malloc_cc(u32 n) {
    void* p = real_malloc_cc(n);
    if (p) memset(p, 0, n);
    return p;
}

// ---- the AI's stray stack read ------------------------------------------------------------------
// The four AI classes' think methods (vftables 0x43d650, 0x43d6cc, 0x43d6f8, 0x43d76c,
// slot 4; thiscall, one float argument, ret 4) add [esp+0x18c] to their timers: the
// dword above their only argument, in the caller's frame, which holds the saved EDI
// of the main loop, a pointer into the game object (docs/dev/replay.md, "The AI's stray
// stack read"). A heap address read as a float: tiny, and different in every run.
// The thunks below record that dword and, in a replay, write the recorded value
// back into the slot before the method runs. Naked, so the method sees the
// caller's stack exactly.

u32 g_aiextra, g_aiextra_mismatches;
void ai_extra_impl(u32* slot, int cls) {
    if (!main_thread() || g_mode == M_OFF) return;
    if (g_mode == M_RECORD) return record(R_AIEXTRA, (u8)cls, *slot, nullptr, 0);
    if (const Header* h = next(R_AIEXTRA)) {
        ++g_aiextra;
        if (*slot != h->value && ++g_aiextra_mismatches <= 5) {
            char line[160];
            wsprintfA(line, "AI stack value %u (class %d): %08x, recorded %08x (written back)\r\n", g_aiextra, cls, *slot, h->value);
            log(line);
        }
        *slot = h->value;
    }
}

// ---- setup ---------------------------------------------------------------------------------

HRESULT(WINAPI* real_create)(void*, u32, void**, void*);

// The system's dinput.dll. For our own Pickup.exe at the first DirectInputCreateA:
// from DllMain (the loader lock, during the exe's static imports) it fails there
// with ERROR_NOACCESS (998). For the original, from DllMain (setup_rec).
bool load_real_dinput() {
    if (real_create) return true;
    char sys[260];
    const u32 n = GetSystemDirectoryA(sys, 240);
    __builtin_memcpy(sys + n, "\\dinput.dll", 12);
    void* real = LoadLibraryA(sys);
    const u32 err = real ? 0 : GetLastError();
    real_create = reinterpret_cast<decltype(real_create)>(real ? GetProcAddress(real, "DirectInputCreateA") : nullptr);
    if (!real_create && g_mode != M_OFF) {
        char line[340];
        wsprintfA(line, "%s: %s (error %u)\r\n", sys, real ? "no DirectInputCreateA" : "not loaded", err);
        log(line);
    }
    return real_create != nullptr;
}

// src/pickup/entry.cpp's export: our own Pickup.exe instead of the original.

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
    // At the top of the address space (MEM_TOP_DOWN), away from where the heap grows:
    // the game's behaviour depends on heap addresses (docs/dev/replay.md), so a replay
    // must leave the heap laid out as in the recording.
    g_data = static_cast<u8*>(VirtualAlloc(nullptr, g_data_size + 16, 0x3000 | 0x100000, 0x04));
    u32 n = 0;
    ReadFile(f, g_data, g_data_size, &n, nullptr);
    CloseHandle(f);
    if (n != g_data_size || g_data_size < 4 || __builtin_memcmp(g_data, &kMagic, 4)) return log("not a pxrec recording\r\n");
    for (u32& c : g_cursor) c = 4;
    g_mode = M_REPLAY;
    g_win_at = next_win();
    wsprintfA(line, "replaying %s (%u bytes)\r\n", path, g_data_size);
    log(line);
}

void setup_rec() {
    g_main_thread = GetCurrentThreadId();  // static imports load on the main thread
    // The original's recordings were made with the system's dinput.dll loaded here,
    // and a replay needs the heap laid out as in the recording: kept for the original.
    if (!our_exe()) load_real_dinput();
    char spec[300];
    const u32 len = GetEnvironmentVariableA("PXREC", spec, sizeof spec);
    if (!len || len >= sizeof spec) return;
    open_files(spec);
    if (g_mode == M_OFF) return;
    // Which original (10.4.2, 10.5.2): an unknown one is left alone, its fixed addresses unknown.
    if (!our_exe()) {
        const Release* r = find_release();
        char line[160];
        if (!r) {
            wsprintfA(line, "unknown program (PE time stamp %08x, image size %x): nothing hooked\r\n", exe_stamp(), exe_image_size());
            log(line);
            g_mode = M_OFF;
            return;
        }
        g_rel = r;
        wsprintfA(line, "release: %s\r\n", r->name);
        log(line);
    }
    real_qpc = reinterpret_cast<decltype(real_qpc)>(patch_import("kernel32.dll", "QueryPerformanceCounter", reinterpret_cast<void*>(&hook_qpc)));
    real_qpf = reinterpret_cast<decltype(real_qpf)>(patch_import("kernel32.dll", "QueryPerformanceFrequency", reinterpret_cast<void*>(&hook_qpf)));
    real_tick = reinterpret_cast<decltype(real_tick)>(patch_import("kernel32.dll", "GetTickCount", reinterpret_cast<void*>(&hook_tick)));
    real_time = reinterpret_cast<decltype(real_time)>(patch_import("msvcrt.dll", "time", reinterpret_cast<void*>(&hook_time)));
    real_srand = reinterpret_cast<decltype(real_srand)>(patch_import("msvcrt.dll", "srand", reinterpret_cast<void*>(&hook_srand)));
    real_rand = reinterpret_cast<decltype(real_rand)>(patch_import("msvcrt.dll", "rand", reinterpret_cast<void*>(&hook_rand)));
    real_euler = reinterpret_cast<decltype(real_euler)>(patch_import("Cc.dll", "?EulerODE@CcODE@@QAEXM@Z", reinterpret_cast<void*>(&hook_euler)));
    real_force = reinterpret_cast<decltype(real_force)>(patch_import("Cc.dll", "?ApplyForce@CcRigidBody@@QAEXAAVCcCoord3d@@0H@Z", reinterpret_cast<void*>(&hook_force)));
    real_impulse = reinterpret_cast<decltype(real_impulse)>(patch_import("Cc.dll", "?ApplyImpulse@CcRigidBody@@QAEXAAVCcCoord3d@@0H@Z", reinterpret_cast<void*>(&hook_impulse)));
    real_static = reinterpret_cast<decltype(real_static)>(patch_import("Cc.dll", "?StaticCollision@CcRigidBody@@QAEXAAVCcCoord3d@@0M@Z", reinterpret_cast<void*>(&hook_static)));
    // The original imports DirectSoundCreate by ordinal (PT-BR's slot 0x43d2a4); our exe by
    // name (5.3): the same hooks, so its sound status replays and logs as the original's.
    if (!our_exe()) patch_dsound(), patch_winmm();
    else real_ds_create = reinterpret_cast<DsCreate>(patch_import("dsound.dll", "DirectSoundCreate", reinterpret_cast<void*>(&hook_ds_create)));
    // Typed characters (7.2.3): the original's PeekMessageA slot, our exe's by name.
    if (!our_exe()) real_peek = reinterpret_cast<PeekMsg>(swap_slot(g_rel->peek, reinterpret_cast<void*>(&hook_peek)));
    else real_peek = reinterpret_cast<PeekMsg>(patch_import("user32.dll", "PeekMessageA", reinterpret_cast<void*>(&hook_peek)));
    if (our_exe()) {  // our exe's WINMM by name (6.4): the same hooks as the original's slots
        real_mci = reinterpret_cast<MciSend>(patch_import("winmm.dll", "mciSendCommandA", reinterpret_cast<void*>(&hook_mci)));
        real_mixer_get = reinterpret_cast<MixerCall>(patch_import("winmm.dll", "mixerGetControlDetailsA", reinterpret_cast<void*>(&hook_mixer_get)));
        real_mixer_controls = reinterpret_cast<MixerCall>(patch_import("winmm.dll", "mixerGetLineControlsA", reinterpret_cast<void*>(&hook_mixer_controls)));
        real_mixer_line = reinterpret_cast<MixerCall>(patch_import("winmm.dll", "mixerGetLineInfoA", reinterpret_cast<void*>(&hook_mixer_line)));
        real_mixer_set = reinterpret_cast<MixerCall>(patch_import("winmm.dll", "mixerSetControlDetails", reinterpret_cast<void*>(&hook_mixer_set)));
    }
    char dbg[4];
    if (GetEnvironmentVariableA("PXDBG", dbg, sizeof dbg) == 1 && dbg[0] == '1')
        g_dbg = true, real_ods = reinterpret_cast<decltype(real_ods)>(patch_import("kernel32.dll", "OutputDebugStringA", reinterpret_cast<void*>(&hook_ods)));
    char live[4];
    g_live = GetEnvironmentVariableA("PXLIVE", live, sizeof live) == 1 && live[0] == '1';
    char frames[4];
    g_frames = GetEnvironmentVariableA("PXFRAMES", frames, sizeof frames) == 1 && frames[0] == '1';
    char dslog[4];
    if (GetEnvironmentVariableA("PXDSLOG", dslog, sizeof dslog) == 1 && dslog[0] == '1') {
        g_dslog = CreateFileA("pxds.log", 0x40000000 /* GENERIC_WRITE */, 1, nullptr, 2 /* CREATE_ALWAYS */, 0x80, nullptr);
        g_dslog_on = g_dslog != kInvalid;
    }
    char netlog[4];
    if (GetEnvironmentVariableA("PXNETLOG", netlog, sizeof netlog) == 1 && netlog[0] == '1') {
        g_netlog = CreateFileA("pxnet.log", 0x4 /* FILE_APPEND_DATA */, 3, nullptr, 2 /* CREATE_ALWAYS */, 0x80, nullptr);
        g_linklog = CreateFileA("pxlink.log", 0x40000000 /* GENERIC_WRITE */, 1, nullptr, 2, 0x80, nullptr);
        g_netlog_on = g_netlog != kInvalid && g_linklog != kInvalid;
    }
    char drop[8];
    const u32 dropl = GetEnvironmentVariableA("PXNETDROP", drop, sizeof drop);
    if (dropl && dropl < sizeof drop && g_netlog_on) {
        for (u32 k = 0; k < dropl && drop[k] >= '0' && drop[k] <= '9'; ++k) g_drop_percent = g_drop_percent * 10 + u32(drop[k] - '0');
        if (g_drop_percent > 100) g_drop_percent = 100;
        char line[80];
        wsprintfA(line, "PXNETDROP: %u%% of received datagrams dropped\r\n", g_drop_percent);
        log(line);
    } else if (dropl) {
        log("PXNETDROP ignored: it needs PXNETLOG=1\r\n");
    }
    patch_net(g_netlog_on);  // our exe's links too since 7.4 (pux_pxrec version 2)
    char zero[8];
    char fr[16];
    const u32 frl = GetEnvironmentVariableA("PXRESTART", fr, sizeof fr);
    if (g_mode == M_RECORD && frl && frl < sizeof fr)
        for (u32 k = 0; k < frl && fr[k] >= '0' && fr[k] <= '9'; ++k) g_force_restart_at = g_force_restart_at * 10 + u32(fr[k] - '0');
    char snapn[16];
    const u32 snl = GetEnvironmentVariableA("PXSNAP", snapn, sizeof snapn);
    if (g_mode == M_RECORD && snl && snl < sizeof snapn) {
        u32 k = 0;
        if (snl > 7 && !__builtin_memcmp(snapn, "events:", 7)) {
            g_snap_events = true;
            k = 7;
            g_stage_size = 1u << 20;
            g_stage = static_cast<u8*>(VirtualAlloc(nullptr, g_stage_size, 0x3000, 4));  // MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE
            if (!g_stage) g_snap_events = false, g_snap_left = 0, k = snl;
        }
        for (; k < snl && snapn[k] >= '0' && snapn[k] <= '9'; ++k) g_snap_left = g_snap_left * 10 + u32(snapn[k] - '0');
        char line[80];
        wsprintfA(line, g_snap_events ? "vehicle snapshots: the first %u updates with an event\r\n" : "vehicle snapshots: the first %u updates\r\n", g_snap_left);
        log(line);
    }
    const u32 zl = GetEnvironmentVariableA("PXZERO", zero, sizeof zero);
    if (zl == 1 && zero[0] == '1') {
        real_new_exe = reinterpret_cast<decltype(real_new_exe)>(patch_import("msvcrt.dll", "??2@YAPAXI@Z", reinterpret_cast<void*>(&zero_new_exe)));
        real_new_cc = reinterpret_cast<decltype(real_new_cc)>(patch_import("msvcrt.dll", "??2@YAPAXI@Z", reinterpret_cast<void*>(&zero_new_cc), "Cc.dll"));
        real_malloc_cc = reinterpret_cast<decltype(real_malloc_cc)>(patch_import("msvcrt.dll", "malloc", reinterpret_cast<void*>(&zero_malloc_cc), "Cc.dll"));
        char zline[100];
        wsprintfA(zline, "zeroed allocations: new %d, Cc new %d, Cc malloc %d\r\n", real_new_exe != nullptr, real_new_cc != nullptr,
                  real_malloc_cc != nullptr);
        log(zline);
    }
    // Our own Pickup.exe (src/pickup) exports where its vtables are; its AI has no
    // stray stack read, so the think thunks stay out (they would write into its frames).
    const PuxExe* ours = our_exe();
    if (!ours) {
        static void* const thunks[4] = {reinterpret_cast<void*>(&think_thunk_0), reinterpret_cast<void*>(&think_thunk_1),
                                        reinterpret_cast<void*>(&think_thunk_2), reinterpret_cast<void*>(&think_thunk_3)};
        for (int k = 0; k < 4; ++k) patch_slot(reinterpret_cast<void**>(g_rel->ai[k]), 4, thunks[k], &g_real_think[k]);
    } else {
        log(ours->version >= 2 ? "our own Pickup.exe (pux_pxrec 2): its car and link vtables; no AI stack thunks\r\n"
                                : "our own Pickup.exe (pux_pxrec): its car vtable; no AI stack thunks\r\n");
    }
    void* vu = nullptr;
    patch_slot(ours ? const_cast<void**>(ours->vehicle) : reinterpret_cast<void**>(g_rel->vehicle), 2, reinterpret_cast<void*>(&hook_vupdate), &vu);
    real_vupdate = reinterpret_cast<decltype(real_vupdate)>(vu);
    char line[200];
    wsprintfA(line, "forces patched: %d %d %d\r\n", real_force != nullptr, real_impulse != nullptr, real_static != nullptr);
    log(line);
    wsprintfA(line, "patched: qpc %d qpf %d tick %d time %d srand %d EulerODE %d\r\n", real_qpc != nullptr, real_qpf != nullptr,
              real_tick != nullptr, real_time != nullptr, real_srand != nullptr, real_euler != nullptr);
    log(line);
    char script[300];
    const u32 sl = GetEnvironmentVariableA("PXSCRIPT", script, sizeof script);
    if (g_mode == M_RECORD && sl && sl < sizeof script) load_script(script);
}

// PXGAME=all | <hex address>,...: our ported game code (pxgame.dll, beside the
// game; src/pxgame) replaces those functions of Pickup.exe (docs/port/game-port.md).
// PXGAME=@<file>: the list read from that file; no file, nothing loaded. refrep.bat
// uses it so that every replay starts with the same environment: the exe's msvcrt
// copies the environment into its heap at start-up, so the list's length moved the
// cars' heap blocks and with them the leftovers the original reads (a car's skid
// sum +0x14c: an extra skid sound; PUE1 10.4.5, docs/dev/replay.md).
void install_game() {
    static char which[8192];  // a list of addresses from pxgame.txt: up to ~900
    u32 n = GetEnvironmentVariableA("PXGAME", which, sizeof which);
    if (!n || n >= sizeof which) return;
    if (which[0] == '@') {
        const HANDLE f = CreateFileA(which + 1, 0x80000000 /* GENERIC_READ */, 1, nullptr, 3 /* OPEN_EXISTING */, 0x80, nullptr);
        if (f == reinterpret_cast<HANDLE>(-1)) return;
        n = 0;
        ReadFile(f, which, sizeof which - 1, &n, nullptr);
        CloseHandle(f);
        while (n && (which[n - 1] == '\r' || which[n - 1] == '\n' || which[n - 1] == ' ')) --n;
        which[n] = 0;
        if (!n) return;
    }
    void* dll = LoadLibraryA("pxgame.dll");
    using Install = int(__cdecl*)(const char*, void (*)(const char*));
    const Install install = reinterpret_cast<Install>(dll ? GetProcAddress(dll, "pxgame_install") : nullptr);
    if (!install) return log("PXGAME: pxgame.dll or pxgame_install missing\r\n");
    char line[80];
    wsprintfA(line, "PXGAME: %d functions substituted\r\n", install(which, &log));
    log(line);
}

// pxgame.dll cannot be loaded from DllMain (the loader lock: LoadLibraryA hangs
// there), so the exe's entry point jumps to entry_stub first: it puts the
// entry's bytes back, installs the game code, and goes on to the entry.
u32 g_entry;
u8 g_entry_bytes[5];
void __stdcall entry_hook() {
    u32 old;
    VirtualProtect(reinterpret_cast<void*>(g_entry), 5, 0x40, &old);
    __builtin_memcpy(reinterpret_cast<void*>(g_entry), g_entry_bytes, 5);
    VirtualProtect(reinterpret_cast<void*>(g_entry), 5, old, &old);
    install_game();
}
__declspec(naked) void entry_stub() {
    __asm {
        call entry_hook
        jmp dword ptr [g_entry]
    }
}
void hook_entry() {
    char which[4];
    const u32 n = GetEnvironmentVariableA("PXGAME", which, sizeof which);
    if (!n || our_exe()) return;  // substitution is for the original exe only
    const u8* image = reinterpret_cast<const u8*>(0x400000);
    const u32 pe = *reinterpret_cast<const u32*>(image + 0x3c);
    g_entry = 0x400000 + *reinterpret_cast<const u32*>(image + pe + 0x28);  // OptionalHeader.AddressOfEntryPoint
    u8* p = reinterpret_cast<u8*>(g_entry);
    __builtin_memcpy(g_entry_bytes, p, 5);
    u32 old;
    VirtualProtect(p, 5, 0x40, &old);
    p[0] = 0xe9;
    const u32 rel = reinterpret_cast<u32>(&entry_stub) - (g_entry + 5);
    __builtin_memcpy(p + 1, &rel, 4);
    VirtualProtect(p, 5, old, &old);
}

void setup() {
    setup_rec();
    hook_entry();
}

void finish() {
    ds_flush();
    if (g_dslog != kInvalid) CloseHandle(g_dslog), g_dslog = kInvalid;
    link_flush();
    if (g_linklog != kInvalid) CloseHandle(g_linklog), g_linklog = kInvalid;
    char line[160];
    if (g_mode == M_RECORD) {
        wsprintfA(line, "net: %u link reads recorded (%u messages), %u sends\r\n", g_net_recv, g_net_recv_msgs, g_net_send);
        log(line);
        if (g_drop_percent) {
            wsprintfA(line, "net: %u of %u received datagrams dropped (PXNETDROP=%u)\r\n", g_dropped, g_drop_seen, g_drop_percent);
            log(line);
        }
        wsprintfA(line, "typed: %u characters recorded\r\n", g_chars);
        log(line);
        flush_rec();
        CloseHandle(g_rec);
        log("recording closed\r\n");
    } else if (g_mode == M_REPLAY) {
        wsprintfA(line, "replay: %u steps compared, %u differ; %u forces compared, %u differ; %u controls compared, %u differ\r\n",
                  g_ode_steps, g_ode_mismatches, g_forces, g_force_mismatches, g_vehin, g_vehin_mismatches);
        log(line);
        wsprintfA(line, "rand: %u compared, %u differ; AI stack values: %u compared, %u differ\r\n", g_rands, g_rand_mismatches,
                  g_aiextra, g_aiextra_mismatches);
        log(line);
        wsprintfA(line, "rand callers: %u compared, %u differ; clock callers: %u compared, %u differ\r\n", g_rand_callers,
                  g_rand_caller_mismatches, g_clock_calls, g_clock_caller_mismatches);
        log(line);
        wsprintfA(line, "sound status: %u replayed, %u differed from the real playback; buffers: %u created, %u differed\r\n",
                  g_ds_status_calls, g_ds_status_changed, g_ds_creates, g_ds_create_changed);
        log(line);
        wsprintfA(line, "cd music: %u MCI and %u mixer results replayed, %u and %u differed from the real calls\r\n", g_mci_calls,
                  g_mixer_calls, g_mci_changed, g_mixer_changed);
        log(line);
        wsprintfA(line, "net: %u link reads replayed (%u messages, %u on another link); %u sends compared, %u differ\r\n", g_net_recv,
                  g_net_recv_msgs, g_net_recv_other, g_net_send, g_net_send_differ);
        log(line);
        wsprintfA(line, "typed: %u characters replayed, %u of them a poll late\r\n", g_chars, g_chars_late);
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
    if (!load_real_dinput()) return (HRESULT)0x80004005;  // E_FAIL
    const HRESULT r = real_create(inst, version, out, outer);
    if (g_mode != M_OFF) {
        char line[100];
        wsprintfA(line, "DirectInputCreateA(%08x, %x): %08x\r\n", reinterpret_cast<u32>(inst), version, (u32)r);
        log(line);
    }
    if (r >= 0 && out && *out && g_mode != M_OFF) {
        void* o3 = nullptr;
        patch_slot(*static_cast<void***>(*out), 3, reinterpret_cast<void*>(&hook_create_device), &o3);
        if (o3) real_create_device = reinterpret_cast<decltype(real_create_device)>(o3);
    }
    return r;
}
}

extern "C" void __cdecl ai_extra(unsigned int* slot, int cls) { ai_extra_impl(slot, cls); }
