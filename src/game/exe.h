// The original Pickup.exe's initialized data, by address: strings, file-name
// formats, tables and the initial values of globals in .rdata (0x43d000-
// 0x441000) and .data (0x441000-0x44e000), including .data's zero-filled tail.
// Not kept in our sources (decision of 2026-11-29): in the substitution build
// it is the live image; natively, a copy of those sections read from the
// player's Pickup.exe (the PT-BR disc) at start-up (exe::load), placed in the
// arena so objects can hold pointers into it; in the standalone Pickup.exe
// (PUX_STANDALONE) the same copy, from PickupOriginal.exe beside it
// (src/pickup/exe.cpp). Constants that are part of the
// instructions (immediates, offsets, sizes) stay in the code.
//
//   exe::str(0x442de0)          a string
//   exe::ref<float>(0x43d550)   a constant (or a global: writable in .data)
//   exe::ptr<T>(addr)           an address of the original translated to ours
#pragma once

#include "game/core.h"

namespace pux::game::exe {

// From the tail of .text (dinput.lib's data formats are linked there: the
// object lists at 0x43b5b0, 0x43c5c0, 0x43c630; read as data, never run)
// through .rdata and .data (its virtual size includes the zero-filled tail).
constexpr u32 kFirst = 0x43b000, kEnd = 0x44e000;

#ifdef PUX_SUBST
template <class T = u8>
inline T* ptr(u32 addr) { return reinterpret_cast<T*>(addr); }
inline bool load(const char*) { return true; }
#else
extern u8* g_copy;  // the copy of kFirst..kEnd
template <class T = u8>
inline T* ptr(u32 addr) { return addr ? reinterpret_cast<T*>(g_copy + (addr - kFirst)) : nullptr; }
// Reads the PT-BR Pickup.exe (checks its size and the sections' places);
// false if it is missing or another version.
bool load(const char* path);
#endif

template <class T>
inline T& ref(u32 addr) { return *ptr<T>(addr); }
inline const char* str(u32 addr) { return ptr<const char>(addr); }
// A pointer the original stored in its data (an address of .rdata/.data)
// read and translated.
template <class T>
inline T* deref(u32 addr) { return ptr<T>(ref<u32>(addr)); }

}  // namespace pux::game::exe
