// The little runtime our Cc.dll needs: no CRT library is linked
// (/NODEFAULTLIB); these come from msvcrt.dll, which the original Cc.dll
// imports too (import library from defs/msvcrt.def).
#pragma once

typedef decltype(sizeof 0) size_t;  // unsigned int on i686

// A Win32 import. In the native port (CC_PORTABLE) these functions come from
// its platform layer instead.
#ifdef CC_PORTABLE
#define CC_IMPORT
#else
#define CC_IMPORT __declspec(dllimport)
#endif
struct FILE;

extern "C" {
char* __cdecl getenv(const char* name);
FILE* __cdecl fopen(const char* path, const char* mode);
int __cdecl fprintf(FILE* f, const char* fmt, ...);
int __cdecl fclose(FILE* f);
void* __cdecl memcpy(void* d, const void* s, size_t n);
void* __cdecl memset(void* d, int c, size_t n);
}

// operator new/delete and _purecall come from msvcrt.dll as well (the
// original's heap: objects may be freed by the other side).
