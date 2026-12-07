// The C runtime functions the game calls (msvcrt.dll in the original). In the
// substitution build they are the exe's own imports (thunks through its slots,
// tools/re/exe_imports.py); in the standalone Pickup.exe (PUX_STANDALONE)
// msvcrt.dll's own, through an import library; natively ours, with msvcrt's
// behaviour where it is visible (rand's sequence). The functions the original
// compiled inline are src/game/crt_subst.cpp's in both 32-bit builds. Add a
// function here when ported code first needs it; call it as crt::name.
#pragma once

#include "game/core.h"
#ifdef PUX_STANDALONE
#include "pickup/win32.h"
#endif

#if defined(PUX_SUBST) || defined(PUX_STANDALONE)
extern "C" {
int __cdecl rand(void);
void __cdecl srand(unsigned);
int __cdecl sprintf(char*, const char*, ...);
int __cdecl strcmp(const char*, const char*);
int __cdecl _stricmp(const char*, const char*);
char* __cdecl strcpy(char*, const char*);
char* __cdecl strcat(char*, const char*);
unsigned __cdecl strlen(const char*);
void* __cdecl memset(void*, int, unsigned);
void* __cdecl memcpy(void*, const void*, unsigned);
}
#endif

namespace pux::pue1::game::crt {

#if defined(PUX_SUBST) || defined(PUX_STANDALONE)
inline int rand() { return ::rand(); }
inline void srand(unsigned s) { ::srand(s); }
using ::memcpy;
using ::memset;
using ::sprintf;
using ::strcat;
using ::strcmp;
using ::strcpy;
using ::strlen;
inline int stricmp(const char* a, const char* b) { return ::_stricmp(a, b); }
#else
// msvcrt's rand: one global state (the game is single-threaded).
extern unsigned rand_state;
inline int rand() {
    rand_state = rand_state * 214013u + 2531011u;
    return int((rand_state >> 16) & 0x7fff);
}
inline void srand(unsigned s) { rand_state = s; }
int sprintf(char* out, const char* fmt, ...);
int strcmp(const char* a, const char* b);
int stricmp(const char* a, const char* b);
char* strcpy(char* d, const char* s);
char* strcat(char* d, const char* s);
unsigned strlen(const char* s);
void* memset(void* d, int c, unsigned n);
void* memcpy(void* d, const void* s, unsigned n);
#endif

}  // namespace pux::pue1::game::crt

// ---- town, scene, markers & content lists (area: town) ----------------------
// Files, strings and directory scans for the town and content loaders. Paths
// are the game's relative ones ("Towns\\Country\\*.tcfg"); natively they are
// resolved under game_dir with '\\' as the separator and names matched
// case-insensitively (formats/files.h), as Windows does on the disc.
#if defined(PUX_SUBST) || defined(PUX_STANDALONE)
struct FILE;
extern "C" {
char* __cdecl _strdup(const char*);
void __cdecl free(void*);
FILE* __cdecl fopen(const char* path, const char* mode);
unsigned __cdecl fread(void* d, unsigned size, unsigned n, FILE* f);
int __cdecl fclose(FILE* f);
char* __cdecl fgets(char* s, int n, FILE* f);
char* __cdecl strstr(const char*, const char*);
char* __cdecl strchr(const char*, int);
char* __cdecl strrchr(const char*, int);
char* __cdecl strncpy(char*, const char*, unsigned);
int __cdecl strncmp(const char*, const char*, unsigned);
int __cdecl _strnicmp(const char*, const char*, unsigned);
char* __cdecl _strlwr(char*);
int __cdecl fscanf(FILE* f, const char* fmt, ...);
long __cdecl strtol(const char*, char**, int);
}
#endif

namespace pux::pue1::game::crt {

// WIN32_FIND_DATAA (0x140): the game reads the attributes (0x10 directory)
// and cFileName.
struct FindData {
    u32 attributes;  // +0x00
    u8 times_size[0x28];
    char name[260];  // +0x2c cFileName
    char alt[14];    // +0x130
    u8 pad[2];
};
static_assert(sizeof(FindData) == 0x140);
constexpr u32 kAttrDirectory = 0x10;

#if defined(PUX_SUBST) || defined(PUX_STANDALONE)
using File = ::FILE;
inline char* strdup(const char* s) { return ::_strdup(s); }
using ::fclose;
using ::fgets;
using ::fopen;
using ::fread;
using ::fscanf;
using ::free;
using ::strchr;
using ::strncmp;
using ::strncpy;
using ::strrchr;
using ::strstr;
using ::strtol;
inline int strnicmp(const char* a, const char* b, unsigned n) { return ::_strnicmp(a, b, n); }
inline char* strlwr(char* s) { return ::_strlwr(s); }
// feof, which the original inlines: msvcrt's FILE _flag (+0xc) & _IOEOF (0x10).
inline bool feof(File* f) { return (reinterpret_cast<const u8*>(f)[0xc] & 0x10) != 0; }
#ifdef PUX_STANDALONE
inline void* find_first(const char* pattern, FindData* d) { return FindFirstFileA(pattern, d); }
inline int find_next(void* h, FindData* d) { return FindNextFileA(h, d); }
inline int find_close(void* h) { return FindClose(h); }
inline void output_debug_string(const char* s) { OutputDebugStringA(s); }
#else
// Through Pickup.exe's import slots (KERNEL32): FindFirstFileA 0x43d2f4,
// FindNextFileA 0x43d2f8, FindClose 0x43d2fc, OutputDebugStringA 0x43d2d4.
inline void* find_first(const char* pattern, FindData* d) {
    return (**reinterpret_cast<void*(__stdcall**)(const char*, FindData*)>(0x43d2f4))(pattern, d);
}
inline int find_next(void* h, FindData* d) { return (**reinterpret_cast<int(__stdcall**)(void*, FindData*)>(0x43d2f8))(h, d); }
inline int find_close(void* h) { return (**reinterpret_cast<int(__stdcall**)(void*)>(0x43d2fc))(h); }
inline void output_debug_string(const char* s) { (**reinterpret_cast<void(__stdcall**)(const char*)>(0x43d2d4))(s); }
#endif
#else
extern const char* game_dir;  // the game's folder (the disc tree); "." by default
// The user's folder, for the one folder the game writes into, "ScreenShots"
// (0x442f28, input.h screenshot()): the game folder may be read-only (inside a
// package, 8.4.1). Null: the game folder, as the original.
extern const char* user_dir;
// The folder a game path is under: user_dir for "ScreenShots\...", else game_dir.
const char* base_dir(const char* path);
struct File;
char* strdup(const char* s);  // in the arena (src/cc's _strdup), so its 32-bit word can be kept
void free(void* p);
File* fopen(const char* path, const char* mode);
unsigned fread(void* d, unsigned size, unsigned n, File* f);
int fclose(File* f);
char* fgets(char* s, int n, File* f);
int fscanf(File* f, const char* fmt, ...);
char* strstr(const char* s, const char* sub);
int32_t strtol(const char* s, char** end, int base);  // msvcrt's: a 32-bit long, saturated
char* strchr(const char* s, int c);
char* strrchr(const char* s, int c);
char* strncpy(char* d, const char* s, unsigned n);
int strncmp(const char* a, const char* b, unsigned n);
int strnicmp(const char* a, const char* b, unsigned n);
char* strlwr(char* s);
bool feof(File* f);
// FindFirstFileA's "dir\\pattern" (* and ?, case-insensitive; "." and ".."
// listed first when the pattern matches them, as Windows does); names sorted.
// (void*)-1 when nothing matches.
void* find_first(const char* pattern, FindData* d);
int find_next(void* h, FindData* d);
int find_close(void* h);
void output_debug_string(const char* s);  // stderr when PUX_LOG is set
#endif

}  // namespace pux::pue1::game::crt
