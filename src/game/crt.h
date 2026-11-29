// The C runtime functions the game calls (msvcrt.dll in the original). In the
// substitution build they are the exe's own imports (thunks through its slots,
// tools/re/exe_imports.py); natively ours, with msvcrt's behaviour where it is
// visible (rand's sequence). Add a function here when ported code first needs
// it; call it as crt::name.
#pragma once

#include "game/core.h"

#ifdef PUX_SUBST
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

namespace pux::game::crt {

#ifdef PUX_SUBST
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

}  // namespace pux::game::crt
