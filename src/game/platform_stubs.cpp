// The platform layer's game-facing functions, natively (src/game/platform_stubs.h:
// what each does in the original and what replaces it). In the substitution
// build these names are the original's (pending.cpp, platform.def).
#include "game/platform_stubs.h"

#include "game/game.h"
#include "game/input.h"

#include "cc/ccmath.h"

#ifndef PUX_SUBST
namespace pux::game {

namespace platform_detail {
using input_detail::com;
// IDirectSoundBuffer: Release 2, GetCurrentPosition 4, GetStatus 9, Stop 18.
constexpr unsigned kRelease = 2, kGetCurrentPosition = 4, kGetStatus = 9, kStop = 18;

// 0x408de0 (sample, owner): the sample (+0x00 owner, +0x04 next, +0x08 prev,
// +0x10 device) out of its owner's list (+0x10: only when it has a device) and
// into the new owner's (head), its device the owner's +0x00.
inline void sample_relink_0x408de0(void* s, void* owner) {
    if (u8* n = ptr<u8>(s, 0x4)) at<u32>(n, 0x8) = at<u32>(s, 0x8);
    if (u8* p = ptr<u8>(s, 0x8)) at<u32>(p, 0x4) = at<u32>(s, 0x4);
    else if (at<u32>(s, 0x10)) at<u32>(ptr<u8>(s, 0x0), 0x10) = at<u32>(s, 0x4);
    at<u32>(s, 0x8) = 0;
    at<u32>(s, 0x4) = 0;
    set_ptr(s, 0x0, owner);
    if (!owner) return;
    at<u32>(s, 0x4) = at<u32>(owner, 0x10);
    if (u8* h = ptr<u8>(owner, 0x10)) set_ptr(h, 0x8, s);
    set_ptr(owner, 0x10, s);
    at<u32>(s, 0x10) = at<u32>(owner, 0x0);
}
}  // namespace platform_detail

// ---- input: none here (input.cpp) ----

// ---- network (milestone 7) ----

// 0x41e030 (link): the link's messages (NETMSG_*) read: none natively.
void net_poll(Game*, u32) {}
// 0x401000: a message buffer cleared: +0x00, +0x04, +0x08 and the dword at +0x0d.
void fn_0x401000(void* p) {
    at<u32>(p, 0x0) = 0;
    at<u32>(p, 0x4) = 0;
    at<u32>(p, 0x8) = 0;
    const u32 z = 0;
    __builtin_memcpy(static_cast<u8*>(p) + 0xd, &z, 4);  // unaligned, as the original
}
// 0x401030: the message buffer's destructor: nothing.
void fn_0x401030(void*) {}
// 0x401060 (info): the server info copied into the link: 16 bytes to +0x14,
// bytes +0x10, +0x11, +0x12 to +0x24, +0x25, +0x26, the strings at +0x13,
// +0x33, +0x53 to +0x27, +0x47, +0x67. (Natively the links may not exist yet:
// the original always has them.)
void fn_0x401060(void* link, void* info) {
    if (!link) return;
    for (unsigned i = 0; i < 16; i += 4) at<u32>(link, 0x14 + i) = at<u32>(info, i);
    at<u8>(link, 0x24) = at<u8>(info, 0x10);
    at<u8>(link, 0x25) = at<u8>(info, 0x11);
    crt::strcpy(&at<char>(link, 0x27), &at<char>(info, 0x13));
    crt::strcpy(&at<char>(link, 0x47), &at<char>(info, 0x33));
    crt::strcpy(&at<char>(link, 0x67), &at<char>(info, 0x53));
    at<u8>(link, 0x26) = at<u8>(info, 0x12);
}
// 0x402f50 (port): the UDP host's socket: WSAStartup fails natively (false;
// nothing changed).
void fn_0x402f50(void*, u32) {}

// ---- sound (milestone 5) ----

// 0x409350 (sample, loop, want 3D) / 0x409390 (sample, volume, pitch, loop) /
// 0x409440 (sample, position, loop): a buffer of the sample's device (slot 0)
// set and played. With no DirectSound buffer behind the sample there is none:
// 0, nothing changed (and natively no sample is ever loaded).
void fn_0x409350(void*, u32, u32) {}
void fn_0x409390(void*, float, float, u32) {}
void fn_0x409440(void*, void*, u32) {}
// 0x408880 (device, prev): the device's next buffer (+0x78 first, next +0x04).
void* fn_0x408880(void* dev, void* prev) {
    if (!dev) return nullptr;  // natively the device may not exist: no buffers
    return prev ? ptr<void>(prev, 0x4) : ptr<void>(dev, 0x78);
}
// 0x409880: a sound buffer (0x60) unlinked from its sample's list (+0x10 next,
// +0x14 prev; the sample +0x0c, its head +0x0c) and its device's (+0x04,
// +0x08; the device +0x00, head +0x78; only when it was the head, the
// device's count +0x6c (3D, +0x1d) or +0x68 lowered), then its 3D buffer
// (+0x24) released and its DirectSound buffer (+0x20) stopped (the sample's
// own, +0x1e) or released.
void obj_0x409880(void* b) {
    using namespace platform_detail;
    if (u8* n = ptr<u8>(b, 0x10)) at<u32>(n, 0x14) = at<u32>(b, 0x14);
    if (u8* p = ptr<u8>(b, 0x14)) at<u32>(p, 0x10) = at<u32>(b, 0x10);
    else if (u8* s = ptr<u8>(b, 0xc)) at<u32>(s, 0xc) = at<u32>(b, 0x10);
    if (u8* n = ptr<u8>(b, 0x4)) at<u32>(n, 0x8) = at<u32>(b, 0x8);
    if (u8* p = ptr<u8>(b, 0x8)) {
        at<u32>(p, 0x4) = at<u32>(b, 0x4);
    } else if (u8* d = ptr<u8>(b, 0x0)) {
        at<u32>(d, 0x78) = at<u32>(b, 0x4);
        const unsigned c = at<u8>(b, 0x1d) ? 0x6c : 0x68;
        at<u32>(d, c) = at<u32>(d, c) - 1;
    }
    if (const u32 w = at<u32>(b, 0x24)) com(w, kRelease);
    if (const u32 w = at<u32>(b, 0x20)) com(w, at<u8>(b, 0x1e) ? kStop : kRelease);
}
// 0x408d80: a sample (0x28) released: its buffers (+0x0c) destroyed and
// freed, its DirectSound buffer (+0x14) released, its name (+0x18) freed,
// +0x18..+0x20 cleared, then out of its owner's list (0x408de0 with none).
void obj_0x408d80(void* s) {
    using namespace platform_detail;
    while (u8* b = ptr<u8>(s, 0xc)) {
        obj_0x409880(b);
        ::operator delete(b);
    }
    input_detail::release(s, 0x14);
    ::operator delete(ptr<void>(s, 0x18));
    at<u32>(s, 0x18) = 0;
    at<u32>(s, 0x1c) = 0;
    at<u32>(s, 0x20) = 0;
    sample_relink_0x408de0(s, nullptr);
}
// 0x408ae0: a sound object freed: its sample names (+0x0c; each +0x00 next,
// +0x04 prev, +0x08 the object, +0x0c the strdup'd name: unlinked, the name
// freed, the entry deleted), its samples (+0x10: each as 0x408d80, then
// deleted), then itself out of its device's list (+0x04 next, +0x08 prev; the
// device +0x00, head +0x7c).
void fn_0x408ae0(void* o) {
    while (u8* e = ptr<u8>(o, 0xc)) {
        if (u8* p = ptr<u8>(e, 0x4)) {
            at<u32>(p, 0x0) = at<u32>(e, 0x0);
            at<u32>(e, 0x4) = 0;
        } else {
            at<u32>(ptr<u8>(e, 0x8), 0xc) = at<u32>(e, 0x0);
        }
        if (u8* n = ptr<u8>(e, 0x0)) {
            at<u32>(n, 0x4) = at<u32>(e, 0x4);  // (+0x04 already cleared when it had a prev: the original's)
            at<u32>(e, 0x0) = 0;
        }
        if (void* name = ptr<void>(e, 0xc)) {
            crt::free(name);
            at<u32>(e, 0xc) = 0;
        }
        ::operator delete(e);
    }
    while (u8* s = ptr<u8>(o, 0x10)) {
        obj_0x408d80(s);
        ::operator delete(s);
    }
    if (u8* n = ptr<u8>(o, 0x4)) at<u32>(n, 0x8) = at<u32>(o, 0x8);
    if (u8* p = ptr<u8>(o, 0x8)) {
        at<u32>(p, 0x4) = at<u32>(o, 0x4);
    } else if (u8* d = ptr<u8>(o, 0x0)) {
        at<u32>(d, 0x7c) = at<u32>(o, 0x4);
    }
    at<u32>(o, 0x8) = 0;
    at<u32>(o, 0x4) = 0;
    at<u32>(o, 0x0) = 0;
}
// 0x408e40 / 0x408e50: a sample's name (+0x18), its +0x1c.
char* fn_0x408e40(void* o) { return ptr<char>(o, 0x18); }
int32_t fn_0x408e50(void* o) { return at<int32_t>(o, 0x1c); }
// 0x409f70: a buffer playing: its flags +0x58 / +0x59, else GetStatus's
// DSBSTATUS_PLAYING; false without a DirectSound buffer (+0x20).
bool fn_0x409f70(void* s) {
    using namespace platform_detail;
    if (!s) return false;
    const u32 w = at<u32>(s, 0x20);
    if (!w) return false;
    if (at<u8>(s, 0x58) || at<u8>(s, 0x59)) return true;
    u32 status = 0;
    if (com(w, kGetStatus, &status) != 0) return false;
    return (status & 1) != 0;
}
// 0x409fc0: a buffer's play cursor (GetCurrentPosition), 0 if it fails or
// without a DirectSound buffer.
int32_t fn_0x409fc0(void* s) {
    using namespace platform_detail;
    if (!s) return 0;
    const u32 w = at<u32>(s, 0x20);
    if (!w) return 0;
    u32 play = 0;
    return com(w, kGetCurrentPosition, &play, static_cast<u32*>(nullptr)) == 0 ? int32_t(play) : 0;
}
// 0x409ff0: a buffer's sample (+0x0c).
void* fn_0x409ff0(void* s) { return s ? ptr<void>(s, 0xc) : nullptr; }
// 0x409320 (sound, a): a buffer of the sample's device (slot 0) and its id
// (+0x18); without a DirectSound buffer none: 0.
u32 fn_0x409320(void*, u32) { return 0; }
// 0x409710 (sound, id): the sample's buffer (+0x0c, next +0x10) with that id
// (+0x18), or null.
void* fn_0x409710(void* s, u32 id) {
    if (!s) return nullptr;
    for (u8* b = ptr<u8>(s, 0xc); b; b = ptr<u8>(b, 0x10))
        if (at<u32>(b, 0x18) == id) return b;
    return nullptr;
}
// 0x408c90 (sound object, format, ...): a sound file loaded into a sample:
// none natively (the original's sample would have no DirectSound buffer, and
// every caller only plays it, which then does nothing, or frees it).
void* sound_load_0x408c90(void*, const char*, const char*, const char*) { return nullptr; }
// 0x4094c0 (sample, position, velocity, loop) / 0x409590 (sample, position,
// velocity, min and max distance, volume, pitch, loop): a buffer of the
// sample's device (slot 0) given the levels that changed and played; its id
// (+0x18), 0 for no sample or no buffer. Natively no sample is ever loaded
// (sound_load_0x408c90 is null), and a sample without a DirectSound buffer
// gets no buffer: 0.
u32 fn_0x4094c0(void*, void*, void*, u32) { return 0; }
u32 fn_0x409590(void*, void*, void*, float, float, float, float, u32) { return 0; }
// 0x409df0 (volume): a buffer's volume (+0x2c, clamped to 0..1, flag +0x5b):
// nothing without the buffer or its DirectSound buffer (+0x20).
void fn_0x409df0(void*, float) {}
// 0x408850 (device, id): the device's buffer (+0x78, next +0x04) with that
// id (+0x18), or null.
void* fn_0x408850(void* dev, u32 id) {
    for (u8* b = ptr<u8>(dev, 0x78); b; b = ptr<u8>(b, 0x4))
        if (at<u32>(b, 0x18) == id) return b;
    return nullptr;
}
// 0x409d90, 0x409dc0, 0x409e50, 0x409e80, 0x409ec0, 0x409f20: a buffer's
// looping, play / stop, two levels, position, velocity, distances: each does
// nothing without the buffer or its DirectSound buffer (+0x20), never had
// natively.
void fn_0x409d90(void*, u32) {}
void fn_0x409dc0(void*, u32) {}
void fn_0x409e50(void*, float) {}
void fn_0x409e80(void*, float, float) {}
void fn_0x409ec0(void*, void*) {}
void fn_0x409f20(void*, void*) {}

// ---- the sound device (milestone 5) ----
// SoundDevice (base vtable 0x43d59c), SoundDevice2D (0x88, 0x43d5d4),
// SoundDevice3D (0x8c, 0x43d5fc): +0x04 / +0x05 (3D) / +0x06 bytes, +0x08 the
// game, +0x0c master volume, +0x10 a second level (1.0), +0x14 the listener's
// CcPosition, +0x24 its CcMatrixRot, +0x50 its velocity, +0x5c..+0x60 those
// changed, +0x64 the next buffer id (1), +0x68 / +0x6c the 2D / 3D buffers
// counted, +0x70, +0x74, +0x78 the buffers, +0x7c the sound objects, +0x80
// the IDirectSound, +0x84 the primary buffer (+0x88 3D: the listener).
// Natively there is no DirectSound: Init (slot 1) fails where the original's
// DirectSoundCreate fails without a sound card, so the init (0x412490) falls
// back from 3D to 2D and logs "Sound - Off", the game keeping the 2D device
// with no IDirectSound, as the original on such a machine. Every slot then
// does what the original does with +0x80 null.
namespace platform_detail {
// 0x4088d0 / 0x40a4e0 (sample, b): slot 0, a buffer for the sample. The
// base: none. 2D / 3D: none for a sample without a DirectSound buffer (+0x14),
// the only kind natively (a buffer needs DirectSound: 0x409740).
void* PUX_THISCALL snd_buffer_none(void*, void*, u32) { return nullptr; }
void* PUX_THISCALL snd_buffer(void*, void* sample, u32) {
    if (!at<u32>(sample, 0x14)) return nullptr;
    return nullptr;  // not reachable natively: no sample has a DirectSound buffer
}
bool PUX_THISCALL snd_init_base(void*, void*) { return true; }  // 0x4086f0
// 0x408700: slot 2 of the base, every sound object (0x408ae0's body) and buffer
// (0x409880) freed.
void PUX_THISCALL snd_shutdown_base(void* d) {
    while (u8* o = ptr<u8>(d, 0x7c)) {
        fn_0x408ae0(o);
        ::operator delete(o);
    }
    while (u8* b = ptr<u8>(d, 0x78)) {
        obj_0x409880(b);
        ::operator delete(b);
    }
}
// 0x40a1c0: slot 2 of 2D / 3D: the primary buffer and IDirectSound released
// (never had natively), then the base's.
void PUX_THISCALL snd_shutdown(void* d) {
    input_detail::release(d, 0x84);
    input_detail::release(d, 0x80);
    snd_shutdown_base(d);
}
// 0x40a020 / 0x40a240 (window): slot 1 of 2D / 3D: shut down (slot 2), the
// base's init, then DirectSoundCreate, which fails natively (no sound
// device): false.
bool PUX_THISCALL snd_init(void* d, void*) {
    vcall(d, 2);
    snd_init_base(d, nullptr);
    return false;
}
// 0x4088e0: slot 3 of the base (and the start of 2D's 0x40a200 and 3D's
// 0x40a540): false without the IDirectSound (+0x80) or primary buffer (+0x84).
bool PUX_THISCALL snd_update(void* d) {
    if (!at<u32>(d, 0x80) || !at<u32>(d, 0x84)) return false;
    return false;  // not reachable natively
}
// 0x408970 / 0x408990 (level): slots 4 and 5, +0x0c / +0x10 set if it changed
// (not equal: NaN too), its flag +0x5c / +0x5d.
inline void snd_level(void* d, unsigned off, unsigned flag, float v) {
    if (at<float>(d, off) == v) return;
    at<u8>(d, flag) = 1;
    at<float>(d, off) = v;
}
void PUX_THISCALL snd_volume(void* d, float v) { snd_level(d, 0xc, 0x5c, v); }
void PUX_THISCALL snd_level2(void* d, float v) { snd_level(d, 0x10, 0x5d, v); }
// 0x4089b0 (CcPosition*): slot 6, the listener's position (4 dwords) if a
// coordinate changed; 0x408a30 (velocity): slot 7, 3 dwords to +0x50.
void PUX_THISCALL snd_position(void* d, void* p) {
    if (at<float>(d, 0x14) == at<float>(p, 0) && at<float>(d, 0x18) == at<float>(p, 4) && at<float>(d, 0x1c) == at<float>(p, 8)) return;
    for (unsigned i = 0; i < 0x10; i += 4) at<u32>(d, 0x14 + i) = at<u32>(p, i);
    at<u8>(d, 0x5e) = 1;
}
void PUX_THISCALL snd_velocity(void* d, void* v) {
    if (at<float>(d, 0x50) == at<float>(v, 0) && at<float>(d, 0x54) == at<float>(v, 4) && at<float>(d, 0x58) == at<float>(v, 8)) return;
    for (unsigned i = 0; i < 0xc; i += 4) at<u32>(d, 0x50 + i) = at<u32>(v, i);
    at<u8>(d, 0x60) = 1;
}
// 0x408a00 (CcMatrixRot*): slot 8, the listener's rotation (0x2c bytes) unless equal.
void PUX_THISCALL snd_rotation(void* d, void* r) {
    if (reinterpret_cast<CcMatrixRot*>(&at<u8>(d, 0x24))->operator==(*static_cast<CcMatrixRot*>(r))) return;
    for (unsigned i = 0; i < 0x2c; i += 4) at<u32>(d, 0x24 + i) = at<u32>(r, i);
    at<u8>(d, 0x5f) = 1;
}
// 0x4087c0: slot 9, a new sound object (0x14: +0x00 the device, +0x04 next,
// +0x08 prev, +0x0c its sample names, +0x10 its samples), the name "."
// (0x441100) registered (0x408be0), at the head of the device's list +0x7c.
void* PUX_THISCALL snd_new_object(void* d) {
    u8* o = static_cast<u8*>(::operator new(0x14));
    if (!o) return nullptr;
    for (unsigned i = 0; i < 0x14; i += 4) at<u32>(o, i) = 0;
    // 0x408be0 (object, format, ...): the name entry (0x10: +0x00 next, +0x04
    // prev, +0x08 the object, +0x0c the strdup'd name) appended unless the
    // object has it (_stricmp).
    char name[0x400];
    crt::sprintf(name, exe::str(0x441100));
    bool have = false;
    for (u8* e = ptr<u8>(o, 0xc); e && !have; e = ptr<u8>(e, 0x0)) have = crt::stricmp(ptr<char>(e, 0xc), name) == 0;
    if (!have) {
        if (u8* e = static_cast<u8*>(::operator new(0x10))) {
            set_ptr(e, 0x8, o);
            at<u32>(e, 0x0) = 0;
            u8* last = ptr<u8>(o, 0xc);
            if (last) {
                while (ptr<u8>(last, 0x0)) last = ptr<u8>(last, 0x0);
                set_ptr(e, 0x4, last);
                set_ptr(last, 0x0, e);
            } else {
                at<u32>(e, 0x4) = 0;
                set_ptr(o, 0xc, e);
            }
            set_ptr(e, 0xc, crt::strdup(name));
        }
    }
    // (the unlink of the new object from a list it is not in: nothing)
    set_ptr(o, 0x0, d);
    if (d) {
        at<u32>(o, 0x4) = at<u32>(d, 0x7c);
        if (u8* h = ptr<u8>(d, 0x7c)) set_ptr(h, 0x8, o);
        set_ptr(d, 0x7c, o);
    }
    return o;
}
#define PUX_SND(f) ::pux::game::slot(&f)
void* const kSoundBase[10] = {PUX_SND(snd_buffer_none), PUX_SND(snd_init_base), PUX_SND(snd_shutdown_base), PUX_SND(snd_update),
                              PUX_SND(snd_volume),      PUX_SND(snd_level2),    PUX_SND(snd_position),      PUX_SND(snd_velocity),
                              PUX_SND(snd_rotation),    PUX_SND(snd_new_object)};
void* const kSound2D[10] = {PUX_SND(snd_buffer), PUX_SND(snd_init),     PUX_SND(snd_shutdown), PUX_SND(snd_update),
                            PUX_SND(snd_volume), PUX_SND(snd_level2),   PUX_SND(snd_position), PUX_SND(snd_velocity),
                            PUX_SND(snd_rotation), PUX_SND(snd_new_object)};
void* const kSound3D[10] = {PUX_SND(snd_buffer), PUX_SND(snd_init),     PUX_SND(snd_shutdown), PUX_SND(snd_update),
                            PUX_SND(snd_volume), PUX_SND(snd_level2),   PUX_SND(snd_position), PUX_SND(snd_velocity),
                            PUX_SND(snd_rotation), PUX_SND(snd_new_object)};
#undef PUX_SND
// 0x408590 (game): the base constructor: the listener at 0 (CcPosition, then
// cleared) with its rotation reset, levels 1.0, buffer ids from 1, no lists.
void* sound_base_ctor(void* d, Game* g) {
    set_ptr(d, 0x8, g);
    set_vtable(d, kSoundBase);
    at<u8>(d, 0x4) = 0, at<u8>(d, 0x5) = 0, at<u8>(d, 0x6) = 0;
    at<float>(d, 0xc) = 1.0f;
    at<float>(d, 0x10) = 1.0f;
    for (unsigned off = 0x14; off <= 0x20; off += 4) at<u32>(d, off) = 0;
    at<u32>(d, 0x50) = 0, at<u32>(d, 0x54) = 0, at<u32>(d, 0x58) = 0;
    reinterpret_cast<CcMatrixRot*>(&at<u8>(d, 0x24))->Reset();
    for (unsigned off = 0x5c; off <= 0x60; ++off) at<u8>(d, off) = 0;
    at<u32>(d, 0x64) = 1;
    for (unsigned off = 0x68; off <= 0x84; off += 4) at<u32>(d, off) = 0;
    return d;
}
}  // namespace platform_detail

// 0x40a000 (game): SoundDevice2D: the base, its vtable, +0x05 = 0.
void* fn_0x40a000(void* d, Game* g) {
    platform_detail::sound_base_ctor(d, g);
    set_vtable(d, platform_detail::kSound2D);
    at<u8>(d, 0x5) = 0;
    return d;
}
// 0x40a220 (game): SoundDevice3D: the base, its vtable, +0x05 = 1.
void* fn_0x40a220(void* d, Game* g) {
    platform_detail::sound_base_ctor(d, g);
    set_vtable(d, platform_detail::kSound3D);
    at<u8>(d, 0x5) = 1;
    return d;
}
// 0x408620: the destructor body: the base's vtable, then its sound objects and
// buffers freed (as 0x408700).
void fn_0x408620(void* d) {
    set_vtable(d, platform_detail::kSoundBase);
    platform_detail::snd_shutdown_base(d);
}

// ---- the network links (milestone 7) ----
// NetHost (base vtable 0x43d478): UdpHost (0xfc, 0x43d4ec), IpxHost? (0xfc,
// 0x43d4a0): +0x14..+0x86 cleared, +0x88 the peers counted, +0x8c the
// maximum (0x100), +0x90 the peers, +0x94 / +0x98 packet queues, +0x9c /
// +0xa0 threads, +0xa4 the socket (-1), +0xa8 the buffer size (0x400), +0xac
// / +0xb0 buffers, +0xb4 / +0xcc / +0xe4 critical sections.
// NetClient (0x43d4d4): UdpClient (0x88, 0x43d504), IpxClient (0x90,
// 0x43d4b8): +0x14 / +0x18 packet queues, +0x1c / +0x1d (bytes) connecting /
// connected, +0x20 the thread, +0x24 the socket (-1), +0x28, +0x2c the buffer
// size (0x400), +0x30..+0x38 buffers, +0x48 (i64) the start time (QPC in ms),
// +0x50 the server's address, then two critical sections.
// Natively no socket ever opens (WSAStartup fails): no peers, no messages,
// connecting fails; the critical sections are not made (nothing else reads
// them).
namespace platform_detail {
bool PUX_THISCALL link_receive(void*, void*) { return false; }  // slot 0: no message (and no peer to time out)
bool PUX_THISCALL link_send(void*, void*) { return false; }     // slot 1: no peer, not connected: nothing sent
void PUX_THISCALL link_service(void*) {}                        // slot 2: no peer to resend to / not connected
void PUX_THISCALL link_nop(void*) {}                            // 0x401030: the bases' slot 2
// 0x401320 (n): the hosts' slot 4, the maximum of peers +0x8c.
void PUX_THISCALL host_set_max(void* h, u32 n) { at<u32>(h, 0x8c) = n; }
// 0x403160 / 0x401330: the hosts' slot 5, closed: no thread, peer, queued
// packet or socket natively; the buffers +0xb0, +0xac freed.
void PUX_THISCALL host_close(void* h) {
    ::operator delete(ptr<void>(h, 0xb0));
    at<u32>(h, 0xb0) = 0;
    ::operator delete(ptr<void>(h, 0xac));
    at<u32>(h, 0xac) = 0;
}
// 0x4045f0 / 0x402220: the clients' slot 5, closed: the buffers +0x38, +0x34,
// +0x30 freed, not connecting nor connected.
void PUX_THISCALL client_close(void* c) {
    static constexpr unsigned kBufs[3] = {0x38, 0x34, 0x30};
    for (unsigned off : kBufs) {
        ::operator delete(ptr<void>(c, off));
        at<u32>(c, off) = 0;
    }
    at<u8>(c, 0x1c) = 0;
    at<u8>(c, 0x1d) = 0;
}
// 0x404340 / 0x401f50: the clients' slot 4, connect: the socket does not
// open, so slot 5 (close) and false.
bool PUX_THISCALL client_connect(void* c) {
    if (at<u8>(c, 0x1c) || at<u8>(c, 0x1d)) return true;  // not reachable natively
    vcall(c, 5);
    return false;
}
// 0x4041b0 / 0x401da0 (port): the clients' slot 6, a datagram to the server:
// no socket (-1), false.
bool PUX_THISCALL client_send_to(void*, u32) { return false; }
void* PUX_THISCALL host_delete(void* h, u32 flags);
void* PUX_THISCALL client_delete(void* c, u32 flags);
void* PUX_THISCALL nethost_delete(void* h, u32 flags);    // 0x4010d0
void* PUX_THISCALL netclient_delete(void* c, u32 flags);  // 0x401d80
#define PUX_NET(f) ::pux::game::slot(&f)
void* const kNetHost[6] = {nullptr, nullptr, PUX_NET(link_nop), PUX_NET(nethost_delete), nullptr, nullptr};  // slots 0, 1, 4, 5 pure
void* const kNetClient[6] = {nullptr, nullptr, PUX_NET(link_nop), PUX_NET(netclient_delete), nullptr, nullptr};
void* const kUdpHost[6] = {PUX_NET(link_receive), PUX_NET(link_send),    PUX_NET(link_service),
                           PUX_NET(host_delete),  PUX_NET(host_set_max), PUX_NET(host_close)};
void* const kIpxHost[6] = {PUX_NET(link_receive), PUX_NET(link_send),    PUX_NET(link_service),
                           PUX_NET(host_delete),  PUX_NET(host_set_max), PUX_NET(host_close)};
void* const kUdpClient[7] = {PUX_NET(link_receive),   PUX_NET(link_send),    PUX_NET(link_service), PUX_NET(client_delete),
                             PUX_NET(client_connect), PUX_NET(client_close), PUX_NET(client_send_to)};
void* const kIpxClient[7] = {PUX_NET(link_receive),   PUX_NET(link_send),    PUX_NET(link_service), PUX_NET(client_delete),
                             PUX_NET(client_connect), PUX_NET(client_close), PUX_NET(client_send_to)};
#undef PUX_NET
void* PUX_THISCALL nethost_delete(void* h, u32 flags) {
    set_vtable(h, kNetHost);
    if (flags & 1) ::operator delete(h);
    return h;
}
void* PUX_THISCALL netclient_delete(void* c, u32 flags) {
    set_vtable(c, kNetClient);
    if (flags & 1) ::operator delete(c);
    return c;
}
// 0x402f00 / 0x4012d0 (flags): the hosts' slot 3: closed, (the critical
// sections deleted,) the base's vtable, freed with flag 1.
void* PUX_THISCALL host_delete(void* h, u32 flags) {
    host_close(h);
    return nethost_delete(h, flags);
}
// 0x404170 / 0x401d40 (flags): the clients' slot 3.
void* PUX_THISCALL client_delete(void* c, u32 flags) {
    client_close(c);
    return netclient_delete(c, flags);
}
// 0x401040 + the hosts' constructors (0x402e70, 0x401240).
void* host_ctor(void* h, void* const* vt) {
    set_vtable(h, kNetHost);
    for (unsigned off = 0x14; off < 0x87; ++off) at<u8>(h, off) = 0;  // 0x1c dwords, a word and a byte
    static constexpr unsigned kZero[8] = {0x88, 0x90, 0x94, 0x98, 0x9c, 0xa0, 0xac, 0xb0};
    for (unsigned off : kZero) at<u32>(h, off) = 0;
    set_vtable(h, vt);
    at<u32>(h, 0x8c) = 0x100;
    at<u32>(h, 0xa4) = 0xffffffffu;
    at<u32>(h, 0xa8) = 0x400;
    return h;
}
// The clients' constructors (0x4040e0, 0x401ca0): the start time is
// QPC x 1000 (0x43d490) / QPF, _ftol (here in double: it is no game value).
void* client_ctor(void* c, void* const* vt, bool ipx) {
    set_vtable(c, vt);
    at<u8>(c, 0x1c) = 0, at<u8>(c, 0x1d) = 0;
    static constexpr unsigned kZero[7] = {0x14, 0x18, 0x20, 0x28, 0x30, 0x34, 0x38};
    for (unsigned off : kZero) at<u32>(c, off) = 0;
    at<u32>(c, 0x24) = 0xffffffffu;
    at<u32>(c, 0x2c) = 0x400;
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
    at<i64>(c, 0x48) = f ? static_cast<i64>(double(t) * exe::ref<double>(0x43d490) / double(f)) : 0;
    if (ipx) {
        for (unsigned off = 0x50; off < 0x5a; ++off) at<u8>(c, off) = 0;
        at<u32>(c, 0x5c) = 0;
    } else {
        at<u32>(c, 0x50) = 0, at<u32>(c, 0x54) = 0;
    }
    return c;
}
}  // namespace platform_detail

void* fn_0x402e70(void* h) { return platform_detail::host_ctor(h, platform_detail::kUdpHost); }
void* fn_0x401240(void* h) { return platform_detail::host_ctor(h, platform_detail::kIpxHost); }
void* fn_0x4040e0(void* c) { return platform_detail::client_ctor(c, platform_detail::kUdpClient, false); }
void* fn_0x401ca0(void* c) { return platform_detail::client_ctor(c, platform_detail::kIpxClient, true); }

// ---- CD audio (milestone 6) ----

// 0x425150 (track) / 0x425270: play a CD track / resume it (MCI). The CD
// device (+0x08) is never open natively: nothing.
// 0x424fc0: the CD device and the mixer's CD line opened (MCI "cdaudio"):
// with +0x21 (no CD audio) nothing (true); else the device +0x08 (never open
// natively) and the mixer control +0x1c cleared, and the open fails (false).
void fn_0x424fc0(Game* g) {
    if (at<u8>(g, 0x21)) return;
    at<u32>(g, 0x8) = 0;
    at<u32>(g, 0x1c) = 0;
}
void fn_0x425150(Game*, u32) {}
void fn_0x425270(Game*) {}

// ---- AVI video (a decoder, not scheduled) ----

// The AVI object (0x1c): +0x00 PAVIFILE, +0x04 PAVISTREAM, +0x08 PGETFRAME,
// +0x0c (byte) ended / closed, +0x10 the frame last decoded (-1), +0x14 /
// +0x18 width, height.
namespace platform_detail {
inline void avi_reset(void* a) {
    at<u32>(a, 0x14) = 0;
    at<u32>(a, 0x18) = 0;
    at<u8>(a, 0xc) = 1;
    at<u32>(a, 0x10) = 0xffffffffu;
}
}  // namespace platform_detail
// 0x43b1c0: constructor (then AVIFileInit: none natively).
void* fn_0x43b1c0(void* a) {
    at<u32>(a, 0x0) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x8) = 0;
    at<u8>(a, 0xc) = 1;
    at<u32>(a, 0x10) = 0xffffffffu;
    at<u32>(a, 0x14) = 0;
    at<u32>(a, 0x18) = 0;
    return a;
}
// 0x43b1f0: closed (the frame decoder, stream and file released: never had
// natively), reset (then AVIFileExit: none natively).
void obj_0x43b1f0(void* a) {
    at<u32>(a, 0x8) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x0) = 0;
    platform_detail::avi_reset(a);
}
// 0x43b240 (path): closed and reset as 0x43b1f0, then AVIFileOpenA, which
// fails natively: false.
bool fn_0x43b240(void* a, const char*) {
    obj_0x43b1f0(a);
    return false;
}
// 0x43b340 (seconds, image): without a stream (+0x04) +0x0c = 1 and false.
bool fn_0x43b340(void* a, float, void*) {
    at<u8>(a, 0xc) = 1;
    return false;
}

}  // namespace pux::game
#endif
