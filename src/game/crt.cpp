#include "game/crt.h"

#ifndef PUX_SUBST
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace pux::game::crt {
unsigned rand_state = 1;
int sprintf(char* out, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsprintf(out, fmt, ap);
    va_end(ap);
    return n;
}
int strcmp(const char* a, const char* b) { return std::strcmp(a, b); }
int stricmp(const char* a, const char* b) {
    // msvcrt's _stricmp compares lowercased bytes (C locale)
    for (;; ++a, ++b) {
        const int x = std::tolower(static_cast<unsigned char>(*a)), y = std::tolower(static_cast<unsigned char>(*b));
        if (x != y || !x) return x - y;
    }
}
char* strcpy(char* d, const char* s) { return std::strcpy(d, s); }
char* strcat(char* d, const char* s) { return std::strcat(d, s); }
unsigned strlen(const char* s) { return unsigned(std::strlen(s)); }
void* memset(void* d, int c, unsigned n) { return std::memset(d, c, n); }
void* memcpy(void* d, const void* s, unsigned n) { return std::memcpy(d, s, n); }
}  // namespace pux::game::crt
#endif
