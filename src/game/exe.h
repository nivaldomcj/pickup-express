// The original Pickup.exe's initialized data, by address: strings, file-name
// formats, tables and the initial values of globals in .rdata (0x43d000-
// 0x441000) and .data (0x441000-0x44e000), including .data's zero-filled tail.
// Not kept in our sources (decision of 2026-11-29): in the substitution build
// it is the live image; natively, a copy of those sections read at start-up
// (exe::load) from the game folder's pux-exe.dat, which pux-install writes from
// the player's Pickup.exe (ROADMAP 10.6, docs/formats/pux-exe-dat.md), or from
// the exe itself in a disc tree or an older install, placed in the arena so
// objects can hold pointers into it; in the standalone Pickup.exe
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
// Reads the PT-BR window from `path`: a game folder (its pux-exe.dat, else its
// Pickup.exe), a pux-exe.dat or an exe (formats/exe_data.h checks the release,
// the sections' places and the file); false if it is missing or another
// release. The standalone exe's (src/pickup/exe.cpp) takes its exe's path.
bool load(const char* path);
#ifndef PUX_STANDALONE
const char* why();  // why the last load failed
#endif
#endif

template <class T>
inline T& ref(u32 addr) { return *ptr<T>(addr); }
inline const char* str(u32 addr) { return ptr<const char>(addr); }
// A pointer the original stored in its data (an address of .rdata/.data)
// read and translated.
template <class T>
inline T* deref(u32 addr) { return ptr<T>(ref<u32>(addr)); }

}  // namespace pux::game::exe
