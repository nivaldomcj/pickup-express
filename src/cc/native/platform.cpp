// The native platform layer: the C runtime and Win32 functions src/cc calls,
// under the names native/crt_names.h gives them and with the sources'
// signatures. Compiled without crt_names.h.
#include "platform.h"

#include "cc/release.h"

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace pux::cc::arena {
void* alloc(decltype(sizeof 0) n);
void free(void* p);
}  // namespace pux::cc::arena

namespace arena = pux::cc::arena;

// A FILE of the sources: an arena object, so it fits their Ptr32<FILE> fields.
struct CcFile {
    std::FILE* f;
};

namespace {
pux::cc::native::OpenFile g_open_file = nullptr;
}
void pux::cc::native::set_open_file(OpenFile open) { g_open_file = open; }

namespace {
pux::cc::native::FailHook g_fail_hook = nullptr;
}
void pux::cc::native::set_fail_hook(FailHook hook) { g_fail_hook = hook; }
void pux::cc::native::fail(const char* fmt, ...) {
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    std::fprintf(stderr, "%s\n", text);
    if (g_fail_hook) g_fail_hook(text);
    std::abort();
}
bool pux::cc::g_pue1 = false;  // src/cc/release.h: set by PUE1's runner

extern "C" {

// ---- files ----------------------------------------------------------------------
CcFile* cc_fopen(const char* path, const char* mode) {
    std::FILE* f = g_open_file ? static_cast<std::FILE*>(g_open_file(path, mode)) : std::fopen(path, mode);
    if (!f) return nullptr;
    auto* h = static_cast<CcFile*>(arena::alloc(sizeof(CcFile)));
    h->f = f;
    return h;
}
int cc_fclose(CcFile* h) {
    const int r = std::fclose(h->f);
    arena::free(h);
    return r;
}
int cc_fprintf(CcFile* h, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int r = std::vfprintf(h->f, fmt, ap);
    va_end(ap);
    return r;
}
unsigned cc_fread(void* dst, unsigned size, unsigned n, CcFile* h) { return static_cast<unsigned>(std::fread(dst, size, n, h->f)); }
unsigned cc_fwrite(const void* src, unsigned size, unsigned n, CcFile* h) { return static_cast<unsigned>(std::fwrite(src, size, n, h->f)); }
int cc_fseek(CcFile* h, long off, int origin) { return std::fseek(h->f, off, origin); }
long cc_ftell(CcFile* h) { return std::ftell(h->f); }

// ---- memory (the arena) ---------------------------------------------------------------
void* cc_malloc(unsigned n) { return arena::alloc(n); }
void* cc_calloc(unsigned n, unsigned size) {
    const auto total = static_cast<unsigned long long>(n) * size;
    void* p = arena::alloc(static_cast<decltype(sizeof 0)>(total));
    if (p) std::memset(p, 0, static_cast<decltype(sizeof 0)>(total));
    return p;
}
void cc_free(void* p) { arena::free(p); }
void* cc_realloc(void* p, decltype(sizeof 0) n);  // arena.cpp
void cc_qsort(void* base, unsigned n, unsigned size, int (*cmp)(const void*, const void*)) { std::qsort(base, n, size, cmp); }

// ---- MSVC C runtime ---------------------------------------------------------------------
char* cc_strdup(const char* s) {
    const auto n = std::strlen(s) + 1;
    auto* d = static_cast<char*>(arena::alloc(n));
    if (d) std::memcpy(d, s, n);
    return d;
}
int cc_stricmp(const char* a, const char* b) {
    // msvcrt compares the lowercased bytes
    for (;; ++a, ++b) {
        const int ca = std::tolower(static_cast<unsigned char>(*a)), cb = std::tolower(static_cast<unsigned char>(*b));
        if (ca != cb || !ca) return ca - cb;
    }
}
char* cc_strlwr(char* s) {
    for (char* p = s; *p; ++p) *p = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));
    return s;
}
int cc_purecall() {
    pux::cc::native::fail("src/cc: pure virtual function call");
}

}  // extern "C"

// ---- built-in renderers in place of gt*.dll ----------------------------------------------
namespace {
struct Device {
    char file[64];
    char name[64];
    unsigned version;
    pux::cc::native::DeviceCreate create;
};
Device g_devices[8];
int g_device_count;

Device* find_device(const char* file) {
    for (int i = 0; i < g_device_count; ++i)
        if (!strcasecmp(g_devices[i].file, file)) return &g_devices[i];
    return nullptr;
}
}  // namespace

void pux::cc::native::add_device(const char* file, const char* name, unsigned version, DeviceCreate create) {
    if (g_device_count == 8) return;
    Device& d = g_devices[g_device_count++];
    std::snprintf(d.file, sizeof d.file, "%s", file);
    std::snprintf(d.name, sizeof d.name, "%s", name);
    d.version = version;
    d.create = create;
}

extern "C" {

void* cc_LoadLibraryA(const char* file) { return find_device(file); }
void* cc_GetProcAddress(void* lib, const char* name) {
    auto* d = static_cast<Device*>(lib);
    if (!std::strcmp(name, "dllName")) return d->name;
    if (!std::strcmp(name, "dllVer")) return &d->version;
    if (!std::strcmp(name, "dllCreate")) return reinterpret_cast<void*>(d->create);
    return nullptr;
}
int cc_FreeLibrary(void*) { return 1; }

// FindFirstFileA over the built-in renderers (only the plugins' "gt*.dll" is
// asked for): the handle points at the index of the next one; each name goes
// to the WIN32_FIND_DATAA's cFileName (+0x2c).
static int g_find_next;
void* cc_FindFirstFileA(const char*, void* data) {
    if (!g_device_count) return reinterpret_cast<void*>(-1);
    std::snprintf(static_cast<char*>(data) + 0x2c, 260, "%s", g_devices[0].file);
    g_find_next = 1;
    return &g_find_next;
}
int cc_FindNextFileA(void* h, void* data) {
    int& next = *static_cast<int*>(h);
    if (next >= g_device_count) return 0;
    std::snprintf(static_cast<char*>(data) + 0x2c, 260, "%s", g_devices[next++].file);
    return 1;
}
int cc_FindClose(void*) { return 1; }

int cc_MessageBoxA(void*, const char* text, const char* caption, unsigned) {
    std::fprintf(stderr, "%s: %s\n", caption, text);
    return 1;
}
void cc_OutputDebugStringA(const char* s) { std::fputs(s, stderr); }

}  // extern "C"
