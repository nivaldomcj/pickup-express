// The C++ ABI of the target: the drop-in Cc.dll is built for 32-bit Windows
// (MSVC ABI: the original's export names, vftable layout and calling
// conventions); every other target (wasm32, the native 64-bit port) uses the
// Itanium ABI.
#pragma once

#if defined(_WIN32) && __SIZEOF_POINTER__ == 4
#define CC_MSVC_ABI 1
#define CC_MSVC_NAME(s) __asm__(s)  // a function's MSVC-mangled export name
#else
#define CC_MSVC_ABI 0
#define CC_MSVC_NAME(s)
#endif

// The C runtime's FILE, as the classes' fields hold it: msvcrt's on the MSVC
// target (it is part of exported names), the native platform layer's handle
// elsewhere (native/platform.cpp; the sources' own FILE is renamed to it by
// native/crt_names.h).
#if CC_MSVC_ABI
struct FILE;
using CcFileT = FILE;
#else
struct CcFile;
using CcFileT = CcFile;
#endif

namespace pux::cc {

// Deletes one of the original's objects through its vftable, as the original
// does: the destructor's slot (MSVC numbering: 0 when the destructor is the
// first virtual function) holds the scalar deleting destructor, called with 1.
// With the Itanium ABI (wasm32, native) that slot is the complete destructor
// and the deleting one, without a flag, follows it.
inline void vdelete_at(void* p, unsigned slot) {
#if CC_MSVC_ABI
    using Fn = void(__thiscall*)(void*, int);
    (reinterpret_cast<Fn*>(*reinterpret_cast<void**>(p)))[slot](p, 1);
#else
    using Fn = void (*)(void*);
    (reinterpret_cast<Fn*>(*reinterpret_cast<void**>(p)))[slot + 1](p);
#endif
}
inline void vdelete(void* p) { vdelete_at(p, 0); }

}  // namespace pux::cc
