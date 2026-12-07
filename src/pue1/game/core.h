// The game logic of Pickup.exe, ported from its assembly (docs/port/game-port.md, docs/game/pickup-exe.md,
// docs/project/stack-research.md "Decisions for milestone 4").
//
// One source, three builds:
//   PUX_SUBST   32-bit Windows, built into pxgame.dll and loaded inside the
//               original Pickup.exe by the dinput proxy, which patches the
//               original's functions to jump to ours (src/pxgame). Objects are
//               the original's, at their own addresses; functions not yet
//               ported are the original's, called at their addresses.
//   native      the game itself (macOS/Linux/Windows, 64-bit): objects in the
//               src/cc arena, every function ours.
//   PUX_STANDALONE  our own 32-bit Pickup.exe (src/pickup): the native
//               branches (our objects, vtables and functions) with the x87
//               arithmetic of the substitution build, Win32, DirectInput,
//               msvcrt and Cc.dll through import libraries
//               (docs/port/pickup-standalone.md).
//
// Game objects keep the original's 32-bit layout as raw bytes, accessed by
// offset (at<T>), with pointers as 32-bit words (ptr<T>, set_ptr: Ptr32 bits)
// and the vtable pointer as a word at +0 pointing to a table of slots (vcall).
// In the substitution build those tables are the original's MSVC vtables;
// natively they are ours (arrays of function pointers in the image, inside the
// arena window). So objects have the same size and offsets everywhere.
#pragma once

#include <stdint.h>  // C headers only: the 32-bit builds are freestanding (no C++ library)

#include "cc/ptr32.h"

#if defined(_WIN32) && !defined(_WIN64)
#define PUX_THISCALL __attribute__((thiscall))
#define PUX_CDECL __attribute__((cdecl))
#else
#define PUX_THISCALL
#define PUX_CDECL
#endif

namespace pux::pue1::game {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i64 = int64_t;

// A field at an original offset of a raw object.
template <class T, class O>
inline T& at(O* obj, unsigned off) {
    return *reinterpret_cast<T*>(reinterpret_cast<u8*>(obj) + off);
}

// A pointer field (a 32-bit word: the pointer itself in 32-bit builds, an
// arena offset natively).
template <class T, class O>
inline T* ptr(O* obj, unsigned off) {
    return pux::cc::ptr_from_bits<T>(at<u32>(obj, off));
}
template <class O, class T>
inline void set_ptr(O* obj, unsigned off, T* p) {
    at<u32>(obj, off) = p ? pux::cc::ptr_bits(p) : 0u;
}

// Slot `i` of the object's vtable (the word at +0), and a call through it.
// Methods are thiscall in the 32-bit builds (ECX = this, the callee pops).
template <class O>
inline void* vslot(O* obj, unsigned i) {
    void** table = pux::cc::ptr_from_bits<void*>(at<u32>(obj, 0));
    return table[i];
}
template <class R = void, class O, class... A>
inline R vcall(O* obj, unsigned i, A... args) {
    using Fn = R(PUX_THISCALL*)(void*, A...);
    return reinterpret_cast<Fn>(vslot(obj, i))(obj, args...);
}
// A function as an entry of one of our vtables. The game calls vtable slots
// thiscall (vcall), so in the 32-bit builds only PUX_THISCALL functions are
// accepted: a slot function with another calling convention would read its
// `this` from the stack (a compile error here instead of a crash on XP).
// Natively there is one convention and any function is accepted.
template <class R, class... A>
inline void* slot(R(PUX_THISCALL* f)(A...)) {
    return reinterpret_cast<void*>(f);
}

// A buffer the original keeps on its stack whose address goes into a 32-bit
// field (DSBUFFERDESC's lpwfxFormat, MIXERLINECONTROLS' pamxctrl): on the stack in the 32-bit builds, in the
// arena natively (where a 32-bit word is an arena offset).
template <unsigned N>
struct Scratch {
#if __SIZEOF_POINTER__ == 4
    alignas(4) u8 bytes[N] = {};
    u8* get() { return bytes; }
#else
    u8* p = static_cast<u8*>(::operator new(N));
    Scratch() { for (unsigned i = 0; i < N; ++i) p[i] = 0; }
    ~Scratch() { ::operator delete(p); }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    u8* get() { return p; }
#endif
};

template <class O>
inline void set_vtable(O* obj, void* const* table) {
    at<u32>(obj, 0) = pux::cc::ptr_bits(const_cast<void**>(table));
}

#ifdef PUX_SUBST
// A function of the original not ported yet (or a data address): at its fixed
// address in Pickup.exe (no relocations; image base 0x400000).
template <class Fn>
inline Fn orig(u32 addr) {
    return reinterpret_cast<Fn>(addr);
}
#endif

}  // namespace pux::pue1::game
