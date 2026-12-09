// The C library functions the original compiled inline (MSVC intrinsics), so
// Pickup.exe has no import slot for them: the substitution build defines its
// own, and so does the standalone Pickup.exe (PUX_STANDALONE; the compiler's
// own copies and fills land here too). (Natively the C library's, through
// crt.cpp.)
#include "game/game.h"
#if defined(PUX_SUBST) || defined(PUX_STANDALONE)
#include "game/crt.h"

#define PUX_NO_BUILTIN __attribute__((no_builtin))
extern "C" {
PUX_NO_BUILTIN void* __cdecl memcpy(void* d, const void* s, unsigned n) {
    auto* a = static_cast<volatile unsigned char*>(d);
    auto* b = static_cast<const unsigned char*>(s);
    while (n--) *a++ = *b++;
    return d;
}
PUX_NO_BUILTIN void* __cdecl memset(void* d, int c, unsigned n) {
    auto* a = static_cast<volatile unsigned char*>(d);
    while (n--) *a++ = static_cast<unsigned char>(c);
    return d;
}
PUX_NO_BUILTIN unsigned __cdecl strlen(const char* s) {
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}
PUX_NO_BUILTIN char* __cdecl strcpy(char* d, const char* s) {
    char* r = d;
    while ((*d++ = *s++)) {
    }
    return r;
}
PUX_NO_BUILTIN char* __cdecl strcat(char* d, const char* s) {
    strcpy(d + strlen(d), s);
    return d;
}
PUX_NO_BUILTIN int __cdecl strcmp(const char* a, const char* b) {
    for (;; ++a, ++b) {
        const unsigned char x = static_cast<unsigned char>(*a), y = static_cast<unsigned char>(*b);
        if (x != y) return x < y ? -1 : 1;  // the inlined repe cmpsb: -1, 0, 1
        if (!x) return 0;
    }
}
}
#endif
