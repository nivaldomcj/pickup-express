// The game logic of Pickup.exe, ported from its assembly (docs/game-port.md, docs/pickup-exe.md,
// docs/stack-research.md "Decisions for milestone 4").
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
//               (docs/pickup-standalone.md).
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

namespace pux::game {

using u8 = uint8_t;
using u32 = uint32_t;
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

}  // namespace pux::game
