// linedump: PhLine::GetBspCollision of the Cc.dll in the current folder on a
// list of segments, the reference for tests/cc_native_check.cpp
// (docs/port/cc-replacement.md, "64-bit native build"). Run in the game's folder,
// where the Cc.dll is the original:
//
//   linedump <scene path> <segments file> <results file> [pc24|pc53|pc64]
//
// The scene is loaded the way src/cc/test/line.inc loads it (a CcWorld, a
// texture group without a device, flags 0). Segments ("PXL1", count, then per
// segment the room's file reference and the start and end points as floats):
// each is a PhLine (constructed on a zeroed block) with start, end, that room,
// portals followed and no dynamic objects. Results ("PXL1", count, then per
// segment the bool, t and the hit normal) are written as they come back. The
// x87 precision defaults to pc24, as gtDirect3D leaves it in the game.
typedef unsigned u32;
typedef decltype(sizeof 0) size_t;

extern "C" {
int _fltused = 0;
__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
__declspec(dllimport) void* __stdcall GetProcAddress(void*, const char*);
__declspec(dllimport) char* __stdcall GetCommandLineA();
__declspec(dllimport) int __cdecl printf(const char*, ...);
__declspec(dllimport) void __cdecl exit(int);
__declspec(dllimport) void* __cdecl malloc(size_t);
__declspec(dllimport) void* __cdecl memset(void*, int, size_t);
__declspec(dllimport) void* __cdecl memcpy(void*, const void*, size_t);
__declspec(dllimport) void* __cdecl fopen(const char*, const char*);
__declspec(dllimport) size_t __cdecl fread(void*, size_t, size_t, void*);
__declspec(dllimport) size_t __cdecl fwrite(const void*, size_t, size_t, void*);
__declspec(dllimport) int __cdecl fclose(void*);

// call_thiscall(fn, this, args, n): pushes args[n-1] .. args[0], calls fn with
// ECX = this, returns EAX (the callee pops its arguments).
u32 __cdecl call_thiscall(const void* fn, void* self, const u32* args, int n);
}

__asm__(R"(
    .intel_syntax noprefix
    .text
    .globl _call_thiscall
_call_thiscall:
    push ebp
    mov ebp, esp
    push esi
    mov ecx, dword ptr [ebp + 20]
    mov esi, dword ptr [ebp + 16]
.Lpush:
    test ecx, ecx
    jz .Lcall
    dec ecx
    push dword ptr [esi + 4*ecx]
    jmp .Lpush
.Lcall:
    mov ecx, dword ptr [ebp + 12]
    call dword ptr [ebp + 8]
    lea esp, [ebp - 4]
    pop esi
    pop ebp
    ret
    .att_syntax
)");

namespace {

bool same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

const char* next_arg(const char*& p, char* buf) {
    while (*p == ' ') ++p;
    if (!*p) return nullptr;
    int n = 0;
    const bool q = *p == '"';
    if (q) ++p;
    while (*p && (q ? *p != '"' : *p != ' ') && n < 511) buf[n++] = *p++;
    if (q && *p) ++p;
    buf[n] = 0;
    return buf;
}

struct Segment {
    u32 room_ref;
    float a[3], b[3];
};
struct Result {
    unsigned char hit, pad[3];
    float t;
    float normal[3];
};

void* need(void* dll, const char* name) {
    void* p = GetProcAddress(dll, name);
    if (!p) {
        printf("Cc.dll has no %s\n", name);
        exit(1);
    }
    return p;
}

int run() {
    char args[5][512];
    int n = 0;
    const char* p = GetCommandLineA();
    char buf[512];
    next_arg(p, buf);  // the program
    while (n < 5 && next_arg(p, buf)) memcpy(args[n++], buf, 512);
    if (n < 3) {
        printf("usage: linedump <scene path> <segments file> <results file> [pc24|pc53|pc64]\n");
        return 2;
    }
    unsigned short cw = 0x007f;  // pc24, round to nearest, exceptions masked
    if (n > 3 && same(args[3], "pc53")) cw = 0x027f;
    if (n > 3 && same(args[3], "pc64")) cw = 0x037f;

    void* const cc = LoadLibraryA("Cc.dll");
    if (!cc) {
        printf("no Cc.dll here\n");
        return 1;
    }
    const void* world_ctor = need(cc, "??0CcWorld@@QAE@XZ");
    const void* group_ctor = need(cc, "??0GtTextureGroup@@QAE@PAVGtDevice@@@Z");
    const void* load = need(cc, "?LoadScene@CcRoom@@QAEPAVCcLoadedScene@@PADPAVGtTextureGroup@@HPAVCcCallback@@@Z");
    const void* room_by_ref = need(cc, "?GetRoomByReference@CcLoadedScene@@QAEPAVCcRoom@@H@Z");
    const void* line_ctor = need(cc, "??0PhLine@@QAE@XZ");
    const void* bsp = need(cc, "?GetBspCollision@PhLine@@QAE_NXZ");

    void* const in = fopen(args[1], "rb");
    if (!in) {
        printf("cannot open %s\n", args[1]);
        return 1;
    }
    char magic[4];
    u32 count = 0;
    if (fread(magic, 4, 1, in) != 1 || fread(&count, 4, 1, in) != 1 || magic[0] != 'P' || magic[3] != '1') {
        printf("%s: not a segment file\n", args[1]);
        return 1;
    }
    auto* const segs = static_cast<Segment*>(malloc(sizeof(Segment) * (count ? count : 1)));
    auto* const res = static_cast<Result*>(malloc(sizeof(Result) * (count ? count : 1)));
    if (fread(segs, sizeof(Segment), count, in) != count) {
        printf("%s: short\n", args[1]);
        return 1;
    }
    fclose(in);

    void* const world = malloc(0x100);
    memset(world, 0, 0x100);
    call_thiscall(world_ctor, world, nullptr, 0);
    void* const group = malloc(0x18);
    const u32 no_device = 0;
    call_thiscall(group_ctor, group, &no_device, 1);
    const u32 load_args[4] = {u32(args[0]), u32(group), 0, 0};
    void* const scene = reinterpret_cast<void*>(call_thiscall(load, world, load_args, 4));
    if (!scene) {
        printf("could not load %s\n", args[0]);
        return 1;
    }

    __asm__ volatile("fldcw %0" : : "m"(cw));
    unsigned char line[0x60];
    u32 hits = 0, rooms_missing = 0;
    for (u32 i = 0; i < count; ++i) {
        const Segment& s = segs[i];
        const u32 ref = s.room_ref;
        void* const room = reinterpret_cast<void*>(call_thiscall(room_by_ref, scene, &ref, 1));
        memset(line, 0, sizeof line);
        call_thiscall(line_ctor, line, nullptr, 0);
        memcpy(line + 0x14, s.a, 12);
        memcpy(line + 0x20, s.b, 12);
        memcpy(line + 0x2c, &room, 4);
        line[0x30] = 1;  // follow portals
        line[0x31] = 0;  // no dynamic BSPs
        Result& r = res[i];
        memset(&r, 0, sizeof r);
        if (room) {
            r.hit = static_cast<unsigned char>(call_thiscall(bsp, line, nullptr, 0) & 0xff) != 0;
            memcpy(&r.t, line + 0x34, 4);
            memcpy(r.normal, line + 0x3c, 12);
        } else {
            ++rooms_missing;
        }
        hits += r.hit;
    }

    void* const out = fopen(args[2], "wb");
    if (!out) {
        printf("cannot write %s\n", args[2]);
        return 1;
    }
    fwrite("PXL1", 4, 1, out);
    fwrite(&count, 4, 1, out);
    fwrite(res, sizeof(Result), count, out);
    fclose(out);
    printf("%s: %u segments, %u hit, %u without a room\n", args[0], count, hits, rooms_missing);
    return rooms_missing ? 1 : 0;
}

}  // namespace

extern "C" void mainCRTStartup() { exit(run()); }
