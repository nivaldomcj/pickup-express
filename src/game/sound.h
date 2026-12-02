// The sound engine, 0x408590..0x40a610 (docs/sound.md), ported from the
// assembly: the devices (SoundDevice base 0x43d59c, SoundDevice2D 0x88 bytes
// 0x43d5d4, SoundDevice3D 0x8c bytes 0x43d5fc), sample groups (0x14), samples
// (0x28: one WAV in one static DirectSound buffer) and voices (0x60: the
// sample's buffer or a duplicate, found by an id that is never reused).
// DirectSound is called through the interfaces' vtables (com()), on the
// objects sys::ds_create gives: the exe's DirectSoundCreate in the substitution
// build (so pxrec's hooks see our calls as the original's), dsound.dll in our
// standalone exe, an emulation natively (none yet: "Sound - Off", as the
// original without a sound card).
//
// Values the original keeps on the x87 stack are X (long double in the 32-bit
// builds: bit-identical under the game's precision control; float natively).
// Quirks kept: volumes are 1000 ln(v) hundredths of a decibel (not DirectSound's
// 2000 log10), _ftol truncates, a new voice plays its first frame at the file's
// own rate (SetFrequency(0)), the volume clamps set no dirty flag, the voice
// counts at device +0x68 / +0x6c only grow (0x409880), and a sample whose
// CreateSoundBuffer failed still loads (silent).
#pragma once

#include "cc/ccmath.h"
#include "game/core.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/input.h"
#include "game/messages.h"
#include "game/settings.h"
#include "game/sys.h"

namespace pux::game {

namespace snd {
// SoundDevice
constexpr unsigned kIs3D = 0x05, kGame = 0x08, kVolume = 0x0c, kPitch = 0x10, kListenerPos = 0x14, kListenerRot = 0x24,
                   kListenerVel = 0x50, kVolumeDirty = 0x5c, kPitchDirty = 0x5d, kPosDirty = 0x5e, kRotDirty = 0x5f,
                   kVelDirty = 0x60, kNextId = 0x64, kCount2D = 0x68, kCount3D = 0x6c, kFreeHw3D = 0x70, kFreeHwMix = 0x74,
                   kVoices = 0x78, kGroups = 0x7c, kDs = 0x80, kPrimary = 0x84, kListener = 0x88;
// Sample (0x28)
constexpr unsigned kSGroup = 0x00, kSNext = 0x04, kSPrev = 0x08, kSVoices = 0x0c, kSDevice = 0x10, kSBuffer = 0x14,
                   kSName = 0x18, kSSize = 0x1c, kSRate = 0x20, kSFile = 0x24;
// Voice (0x60)
constexpr unsigned kVDevice = 0x00, kVNext = 0x04, kVPrev = 0x08, kVSample = 0x0c, kVSNext = 0x10, kVSPrev = 0x14,
                   kVId = 0x18, kVWant3D = 0x1c, kVIs3D = 0x1d, kVBorrowed = 0x1e, kVBuffer = 0x20, kV3D = 0x24,
                   kVLoop = 0x28, kVVolume = 0x2c, kVPitch = 0x30, kVMin = 0x34, kVMax = 0x38, kVPos = 0x3c, kVVel = 0x4c,
                   kVHold = 0x58, kVHalted = 0x59, kVPending = 0x5a, kVVolDirty = 0x5b, kVPitchDirty = 0x5c,
                   kVDistDirty = 0x5d, kVPosDirty = 0x5e, kVVelDirty = 0x5f;
}  // namespace snd

// DirectSound's vtable slots (dsound.h, DirectX 7).
namespace ds {
constexpr unsigned kQueryInterface = 0, kRelease = 2;
constexpr unsigned kCreateSoundBuffer = 3, kGetCaps = 4, kDuplicateSoundBuffer = 5, kSetCooperativeLevel = 6,
                   kSetSpeakerConfig = 9;  // IDirectSound
constexpr unsigned kGetCurrentPosition = 4, kGetStatus = 9, kLock = 11, kPlay = 12, kSetCurrentPosition = 13,
                   kSetFormat = 14, kSetVolume = 15, kSetPan = 16, kSetFrequency = 17, kStop = 18, kUnlock = 19,
                   kRestore = 20;  // IDirectSoundBuffer
constexpr unsigned kSetMaxDistance = 16, kSetMinDistance = 17, kSetMode = 18, kSetPosition = 19,
                   kSetVelocity = 20;  // IDirectSound3DBuffer
constexpr unsigned kSetDistanceFactor = 11, kSetDopplerFactor = 12, kSetOrientation = 13, kListenerSetPosition = 14,
                   kSetRolloffFactor = 15, kListenerSetVelocity = 16, kCommitDeferredSettings = 17;  // IDirectSound3DListener
constexpr u32 kIID3DBuffer = 0x43dc88, kIID3DListener = 0x43dc98;  // the exe's IIDs
constexpr int32_t kBufferLost = int32_t(0x88780096u);                // DSERR_BUFFERLOST
}  // namespace ds

// The devices' vtables: the original's in the substitution build, ours natively (sound.cpp).
namespace sound_vt {
#ifdef PUX_SUBST
inline void* const* base() { return reinterpret_cast<void* const*>(0x43d59c); }
inline void* const* two_d() { return reinterpret_cast<void* const*>(0x43d5d4); }
inline void* const* three_d() { return reinterpret_cast<void* const*>(0x43d5fc); }
#else
extern void* const kBase[10];
extern void* const k2D[10];
extern void* const k3D[10];
inline void* const* base() { return kBase; }
inline void* const* two_d() { return k2D; }
inline void* const* three_d() { return k3D; }
#endif
}  // namespace sound_vt

namespace sound_detail {
using input_detail::com;
using input_detail::release;
inline u32 word(void* o, unsigned off) { return at<u32>(o, off); }
// A buffer the original keeps on its stack whose address goes into a 32-bit
// field (DSBUFFERDESC's lpwfxFormat): on the stack in the 32-bit builds, in the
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

// 0x408a80 (what, hr): the result checked (the message is unused): hr == 0.
inline bool ok(int32_t hr) { return hr == 0; }

// A voice's volume in hundredths of a decibel (0x4099af, 0x409a82, 0x409b01,
// 0x409c4b): v = master volume x the voice's; 0 or less (not unordered):
// -10000; else _ftol(ln v x 1000.0) at least -10000 and at most 0.
template <class X>
inline int32_t hundredths(void* dev, void* v) {
    const X x = X(at<float>(dev, snd::kVolume)) * X(at<float>(v, snd::kVVolume));
    if (x <= X(0.0f)) return -10000;  // fcom; test ah, 0x41; jp: greater or unordered go on
    int32_t r = int32_t(msg_detail::ftol<X>(ln<X>(x) * X(1000.0)));
    if (r < -10000) r = -10000;
    return r > 0 ? 0 : r;
}

// 0x408de0 (sample, group): the sample out of its group's list (+0x10, only
// with a device) and into the new group's (head), its device the group's +0x00.
inline void sample_relink_0x408de0(void* s, void* group) {
    if (u8* n = ptr<u8>(s, snd::kSNext)) at<u32>(n, snd::kSPrev) = at<u32>(s, snd::kSPrev);
    if (u8* p = ptr<u8>(s, snd::kSPrev)) at<u32>(p, snd::kSNext) = at<u32>(s, snd::kSNext);
    else if (at<u32>(s, snd::kSDevice)) at<u32>(ptr<u8>(s, snd::kSGroup), 0x10) = at<u32>(s, snd::kSNext);
    at<u32>(s, snd::kSPrev) = 0;
    at<u32>(s, snd::kSNext) = 0;
    set_ptr(s, snd::kSGroup, group);
    if (!group) return;
    at<u32>(s, snd::kSNext) = at<u32>(group, 0x10);
    if (u8* h = ptr<u8>(group, 0x10)) set_ptr(h, snd::kSPrev, s);
    set_ptr(group, 0x10, s);
    at<u32>(s, snd::kSDevice) = at<u32>(group, 0x0);
}
}  // namespace sound_detail

// ---- voices (0x60) -----------------------------------------------------------------

// 0x409880: a voice out of its sample's list (+0x10 next, +0x14 prev; the
// sample's head +0x0c) and its device's (+0x04, +0x08; head +0x78: only when it
// was the head is the device's count +0x6c (3D) or +0x68 lowered, so they
// mostly grow), its 3D interface released, then its DirectSound buffer stopped
// (the sample's own, +0x1e) or released.
inline void sound_voice_free_0x409880(void* b) {
    using namespace sound_detail;
    if (u8* n = ptr<u8>(b, snd::kVSNext)) at<u32>(n, snd::kVSPrev) = at<u32>(b, snd::kVSPrev);
    if (u8* p = ptr<u8>(b, snd::kVSPrev)) at<u32>(p, snd::kVSNext) = at<u32>(b, snd::kVSNext);
    else if (u8* s = ptr<u8>(b, snd::kVSample)) at<u32>(s, snd::kSVoices) = at<u32>(b, snd::kVSNext);
    if (u8* n = ptr<u8>(b, snd::kVNext)) at<u32>(n, snd::kVPrev) = at<u32>(b, snd::kVPrev);
    if (u8* p = ptr<u8>(b, snd::kVPrev)) {
        at<u32>(p, snd::kVNext) = at<u32>(b, snd::kVNext);
    } else if (u8* d = ptr<u8>(b, snd::kVDevice)) {
        at<u32>(d, snd::kVoices) = at<u32>(b, snd::kVNext);
        const unsigned c = at<u8>(b, snd::kVIs3D) ? snd::kCount3D : snd::kCount2D;
        at<u32>(d, c) = at<u32>(d, c) - 1;
    }
    if (const u32 w = word(b, snd::kV3D)) com(w, ds::kRelease);
    if (const u32 w = word(b, snd::kVBuffer)) com(w, at<u8>(b, snd::kVBorrowed) ? ds::kStop : ds::kRelease);
}

// 0x409740 (sample, want 3D): a voice of the sample, at the head of its
// sample's and its device's lists; is 3D when the device is (+0x05) and 3D was
// asked for. With an IDirectSound: the sample's own buffer for its first voice
// (+0x1e), a DuplicateSoundBuffer for the others; on a 3D device every voice's
// IDirectSound3DBuffer; then SetVolume(-9999). Counted (+0x6c 3D, +0x68), all
// its levels to be set (+0x5b..+0x5f).
inline void* sound_voice_ctor_0x409740(void* b, void* sample, u32 want3d) {
    using namespace sound_detail;
    at<u8>(b, snd::kVWant3D) = u8(want3d);
    at<float>(b, snd::kVVolume) = 1.0f;
    at<float>(b, snd::kVPitch) = 1.0f;
    at<u32>(b, snd::kVId) = 0;
    at<u32>(b, snd::kVSNext) = 0, at<u32>(b, snd::kVSPrev) = 0;
    at<u32>(b, snd::kVDevice) = 0, at<u32>(b, snd::kVNext) = 0, at<u32>(b, snd::kVPrev) = 0;
    at<u8>(b, snd::kVIs3D) = 0, at<u8>(b, snd::kVBorrowed) = 0;
    at<u32>(b, snd::kVBuffer) = 0, at<u32>(b, snd::kV3D) = 0;
    at<u8>(b, snd::kVLoop) = 0;
    at<float>(b, snd::kVMin) = 10.0f;
    at<float>(b, snd::kVMax) = 100.0f;
    at<u32>(b, snd::kVPos) = 0, at<u32>(b, snd::kVPos + 4) = 0, at<u32>(b, snd::kVPos + 8) = 0;
    at<u32>(b, snd::kVVel) = 0, at<u32>(b, snd::kVVel + 4) = 0, at<u32>(b, snd::kVVel + 8) = 0;
    at<u8>(b, snd::kVHold) = 0, at<u8>(b, snd::kVHalted) = 0, at<u8>(b, snd::kVPending) = 0;
    set_ptr(b, snd::kVSample, sample);
    if (sample) {
        at<u32>(b, snd::kVSNext) = at<u32>(sample, snd::kSVoices);
        if (u8* h = ptr<u8>(sample, snd::kSVoices)) set_ptr(h, snd::kVSPrev, b);
        set_ptr(sample, snd::kSVoices, b);
    }
    u8* dev = ptr<u8>(sample, snd::kSDevice);
    set_ptr(b, snd::kVDevice, dev);
    if (dev) {
        at<u32>(b, snd::kVNext) = at<u32>(dev, snd::kVoices);
        if (u8* h = ptr<u8>(dev, snd::kVoices)) set_ptr(h, snd::kVPrev, b);
        set_ptr(dev, snd::kVoices, b);
    }
    at<u8>(b, snd::kVIs3D) = at<u8>(dev, snd::kIs3D) & at<u8>(b, snd::kVWant3D);
    if (const u32 dsw = word(dev, snd::kDs)) {
        if (!at<u32>(b, snd::kVSNext)) {
            at<u8>(b, snd::kVBorrowed) = 1;
            at<u32>(b, snd::kVBuffer) = at<u32>(sample, snd::kSBuffer);
        } else {
            com(dsw, ds::kDuplicateSoundBuffer, at<u32>(sample, snd::kSBuffer), &at<u32>(b, snd::kVBuffer));
        }
        if (at<u8>(dev, snd::kIs3D))
            com(at<u32>(b, snd::kVBuffer), ds::kQueryInterface, exe::ptr<const void>(ds::kIID3DBuffer), &at<u32>(b, snd::kV3D));
    }
    com(at<u32>(b, snd::kVBuffer), ds::kSetVolume, int32_t(-9999));
    const unsigned c = at<u8>(b, snd::kVIs3D) ? snd::kCount3D : snd::kCount2D;
    at<u32>(dev, c) = at<u32>(dev, c) + 1;
    for (unsigned f = snd::kVVolDirty; f <= snd::kVVelDirty; ++f) at<u8>(b, f) = 1;
    return b;
}

// 0x409910: a voice's per-frame update (from the device's, 0x4088e0). A pending
// Play (+0x5a, not held +0x58) first stops and rewinds it. A 3D voice (+0x1d)
// gets its changed position, velocity and distances (deferred), and its volume
// when it or the master changed. A 2D voice asked for as 3D (+0x1c, on a 2D
// device) is placed by hand: full volume within its min distance, -10000 beyond
// its max, linear in hundredths of a decibel between; a pan from the listener's
// right axis (row 0), -1000 log2(1 - c^2) with c the direction's cosine, 0
// within 0.1. A plain voice gets its volume when changed. Then the frequency,
// rate x master pitch x pitch: below 100 Hz stopped and kept (+0x59), else set
// (at most 100,000) and a halted voice played again. Then a pending Play: 3D
// mode normal (3D) or disabled (2D on a 3D device), SetFrequency(0) (the file's
// rate for this frame: the pitch is set again next update), Play with LOOPING
// and TERMINATEBY_DISTANCE (3D), Restore and retry while the buffer is lost.
template <class X>
inline void sound_voice_update_0x409910(void* b) {
    using namespace sound_detail;
    using Fp = pux::cc::Fpu<X>;
    const u32 buf = word(b, snd::kVBuffer);
    if (!buf) return;
    u8* dev = ptr<u8>(b, snd::kVDevice);
    if (at<u8>(b, snd::kVPending) && !at<u8>(b, snd::kVHold)) {
        com(buf, ds::kStop);
        com(word(b, snd::kVBuffer), ds::kSetCurrentPosition, u32(0));
    }
    if (at<u8>(b, snd::kVIs3D)) {
        const u32 b3 = word(b, snd::kV3D);
        if (at<u8>(b, snd::kVPosDirty))
            com(b3, ds::kSetPosition, at<float>(b, snd::kVPos), at<float>(b, snd::kVPos + 4), at<float>(b, snd::kVPos + 8), u32(1));
        if (at<u8>(b, snd::kVVelDirty))
            com(word(b, snd::kV3D), ds::kSetVelocity, at<float>(b, snd::kVVel), at<float>(b, snd::kVVel + 4),
                at<float>(b, snd::kVVel + 8), u32(1));
        if (at<u8>(b, snd::kVDistDirty)) {
            com(word(b, snd::kV3D), ds::kSetMinDistance, at<float>(b, snd::kVMin), u32(1));
            com(word(b, snd::kV3D), ds::kSetMaxDistance, at<float>(b, snd::kVMax), u32(1));
        }
        if (at<u8>(b, snd::kVVolDirty) || at<u8>(dev, snd::kVolumeDirty)) {
            com(word(b, snd::kVBuffer), ds::kSetVolume, hundredths<X>(dev, b));
            at<u8>(b, snd::kVVolDirty) = 0;
        }
        at<u8>(b, snd::kVDistDirty) = 0, at<u8>(b, snd::kVVelDirty) = 0, at<u8>(b, snd::kVPosDirty) = 0;
    } else if (at<u8>(b, snd::kVWant3D)) {
        if (at<u8>(dev, snd::kPosDirty) || at<u8>(dev, snd::kRotDirty) || at<u8>(dev, snd::kVolumeDirty) ||
            at<u8>(b, snd::kVPosDirty) || at<u8>(b, snd::kVDistDirty) || at<u8>(b, snd::kVVolDirty)) {
            const float dx = F(X(at<float>(b, snd::kVPos)) - X(at<float>(dev, snd::kListenerPos)));
            const float dy = F(X(at<float>(b, snd::kVPos + 4)) - X(at<float>(dev, snd::kListenerPos + 4)));
            const X dz80 = X(at<float>(b, snd::kVPos + 8)) - X(at<float>(dev, snd::kListenerPos + 8));
            const float dz = F(dz80);
            const X dist80 = Fp::sqrt((dz80 * X(dz) + X(dy) * X(dy)) + X(dx) * X(dx));
            const float dist = F(dist80);
            const float dmin = at<float>(b, snd::kVMin), dmax = at<float>(b, snd::kVMax);
            if (dist80 <= X(dmin)) {  // fcomp; test ah, 0x41; jp: greater or unordered go on
                com(word(b, snd::kVBuffer), ds::kSetVolume, hundredths<X>(dev, b));
            } else if (dist > dmax) {  // and 0x4100; jne: less, equal or unordered interpolate
                com(word(b, snd::kVBuffer), ds::kSetVolume, int32_t(-10000));
            } else {
                const int32_t v = hundredths<X>(dev, b);
                const int32_t span = -10000 - v;
                const X t = (X(dist) - X(dmin)) / (X(dmax) - X(dmin));
                com(word(b, snd::kVBuffer), ds::kSetVolume, int32_t(msg_detail::ftol<X>(t * X(span) + X(v))));
            }
            int32_t pan = 0;
            if (dist > 0.1f) {  // 0x43d5d0; and 0x4100; jne: not greater: pan 0
                const float* r = &at<float>(dev, snd::kListenerRot);
                const X c = ((X(dz) * X(r[2]) + X(dy) * X(r[1])) + X(dx) * X(r[0])) / X(dist);
                const X l2 = ln<X>(X(1.0f) - c * c) / ln<X>(X(2.0));  // 0x43d550, 0x43d5c8
                int32_t p = int32_t(msg_detail::ftol<X>(l2 * X(-1000.0)));  // 0x43d498
                if (p > 10000) p = 10000;
                pan = c > X(0.0f) ? p : int32_t(0u - u32(p));
            }
            com(word(b, snd::kVBuffer), ds::kSetPan, pan);
        }
        at<u8>(b, snd::kVDistDirty) = 0, at<u8>(b, snd::kVPosDirty) = 0;
    } else if (at<u8>(b, snd::kVVolDirty) || at<u8>(dev, snd::kVolumeDirty)) {
        com(word(b, snd::kVBuffer), ds::kSetVolume, hundredths<X>(dev, b));
    }
    const u8 pitch_dirty = at<u8>(b, snd::kVPitchDirty);
    at<u8>(b, snd::kVVolDirty) = 0;
    if (pitch_dirty || at<u8>(dev, snd::kPitchDirty)) {
        u8* s = ptr<u8>(b, snd::kVSample);
        const u32 f = u32(msg_detail::ftol<X>(X(at<int32_t>(s, snd::kSRate)) * X(at<float>(dev, snd::kPitch)) *
                                              X(at<float>(b, snd::kVPitch))));
        if (f < 100) {
            com(word(b, snd::kVBuffer), ds::kStop);
            at<u8>(b, snd::kVHalted) = 1;
        } else {
            com(word(b, snd::kVBuffer), ds::kSetFrequency, f > 100000 ? u32(100000) : f);
            at<u8>(b, snd::kVPending) = at<u8>(b, snd::kVPending) | at<u8>(b, snd::kVHalted);
            at<u8>(b, snd::kVHalted) = 0;
        }
    }
    const u8 pending = at<u8>(b, snd::kVPending);
    at<u8>(b, snd::kVPitchDirty) = 0;
    if (!pending) return;
    if (!at<u8>(b, snd::kVHalted)) {
        const u32 flags = (at<u8>(b, snd::kVLoop) ? 1u : 0u) | (at<u8>(b, snd::kVIs3D) ? 0x10u : 0u);
        if (at<u8>(b, snd::kVIs3D)) com(word(b, snd::kV3D), ds::kSetMode, u32(0), u32(1));
        else if (const u32 b3 = word(b, snd::kV3D)) com(b3, ds::kSetMode, u32(2), u32(1));
        com(word(b, snd::kVBuffer), ds::kSetFrequency, u32(0));
        at<u8>(b, snd::kVPitchDirty) = 1;
        at<u8>(b, snd::kVVolDirty) = 1;
        for (;;) {
            const int32_t hr = com(word(b, snd::kVBuffer), ds::kPlay, u32(0), u32(0), flags);
            if (hr != ds::kBufferLost) break;
            com(word(b, snd::kVBuffer), ds::kRestore);
        }
    }
    at<u8>(b, snd::kVPending) = 0;
    at<u8>(b, snd::kVHold) = 0;
}

// The voice setters (0x409d90..0x409f20): nothing without the voice or its
// DirectSound buffer; each level stored and marked when it changed (not equal:
// unordered too).
// 0x409d90 (loop): +0x28, a Play pending; true when set.
inline bool sound_voice_play_0x409d90(void* b, u32 loop) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return false;
    at<u8>(b, snd::kVLoop) = u8(loop);
    at<u8>(b, snd::kVPending) = 1;
    return true;
}
// 0x409dc0 (resume): at once, not deferred: Play(0, 0, 0) (no LOOPING, even for
// a looped voice) or Stop (the next device update then frees the voice).
inline void sound_voice_pause_0x409dc0(void* b, u32 resume) {
    using namespace sound_detail;
    if (!b) return;
    const u32 buf = word(b, snd::kVBuffer);
    if (!buf) return;
    if (u8(resume)) com(buf, ds::kPlay, u32(0), u32(0), u32(0));
    else com(buf, ds::kStop);
}
// 0x409df0 / the volume of 0x409390, 0x409590: above 1.0 stored as 1.0, below
// 0 as 0, both without marking it (0x43d550, 0x43d520).
inline void sound_voice_volume(void* b, float v) {
    if (at<float>(b, snd::kVVolume) == v) return;
    if (v > 1.0f) {
        at<float>(b, snd::kVVolume) = 1.0f;
    } else if (v < 0.0f) {
        at<float>(b, snd::kVVolume) = 0.0f;
    } else {
        at<u8>(b, snd::kVVolDirty) = 1;
        at<float>(b, snd::kVVolume) = v;
    }
}
inline void sound_voice_volume_0x409df0(void* b, float v) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return;
    sound_voice_volume(b, v);
}
inline void sound_voice_pitch(void* b, float v) {
    if (at<float>(b, snd::kVPitch) == v) return;
    at<u8>(b, snd::kVPitchDirty) = 1;
    at<float>(b, snd::kVPitch) = v;
}
inline void sound_voice_pitch_0x409e50(void* b, float v) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return;
    sound_voice_pitch(b, v);
}
inline void sound_voice_distances(void* b, float dmin, float dmax) {
    if (at<float>(b, snd::kVMin) == dmin && at<float>(b, snd::kVMax) == dmax) return;
    at<float>(b, snd::kVMin) = dmin;
    at<float>(b, snd::kVMax) = dmax;
    at<u8>(b, snd::kVDistDirty) = 1;
}
inline void sound_voice_distances_0x409e80(void* b, float dmin, float dmax) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return;
    sound_voice_distances(b, dmin, dmax);
}
// A position (4 dwords copied: a CcPosition) or a velocity (3), when x, y or z changed.
inline void sound_voice_position(void* b, void* p) {
    if (at<float>(b, snd::kVPos) == at<float>(p, 0) && at<float>(b, snd::kVPos + 4) == at<float>(p, 4) &&
        at<float>(b, snd::kVPos + 8) == at<float>(p, 8))
        return;
    for (unsigned i = 0; i < 0x10; i += 4) at<u32>(b, snd::kVPos + i) = at<u32>(p, i);
    at<u8>(b, snd::kVPosDirty) = 1;
}
inline void sound_voice_velocity(void* b, void* v) {
    if (at<float>(b, snd::kVVel) == at<float>(v, 0) && at<float>(b, snd::kVVel + 4) == at<float>(v, 4) &&
        at<float>(b, snd::kVVel + 8) == at<float>(v, 8))
        return;
    for (unsigned i = 0; i < 0xc; i += 4) at<u32>(b, snd::kVVel + i) = at<u32>(v, i);
    at<u8>(b, snd::kVVelDirty) = 1;
}
inline void sound_voice_position_0x409ec0(void* b, void* p) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return;
    sound_voice_position(b, p);
}
inline void sound_voice_velocity_0x409f20(void* b, void* v) {
    if (!b || !at<u32>(b, snd::kVBuffer)) return;
    sound_voice_velocity(b, v);
}
// 0x409f70: playing: held or halted (+0x58, +0x59), else GetStatus's
// DSBSTATUS_PLAYING; false on an error or without a DirectSound buffer.
inline bool sound_voice_playing_0x409f70(void* b) {
    using namespace sound_detail;
    if (!b) return false;
    const u32 w = word(b, snd::kVBuffer);
    if (!w) return false;
    if (at<u8>(b, snd::kVHold) || at<u8>(b, snd::kVHalted)) return true;
    u32 status = 0;
    if (com(w, ds::kGetStatus, &status) != 0) return false;
    return (status & 1) != 0;
}
// 0x409fc0: the play cursor (GetCurrentPosition), 0 on failure or without a buffer.
inline int32_t sound_voice_cursor_0x409fc0(void* b) {
    using namespace sound_detail;
    if (!b) return 0;
    const u32 w = word(b, snd::kVBuffer);
    if (!w) return 0;
    u32 play = 0;
    return com(w, ds::kGetCurrentPosition, &play, static_cast<u32*>(nullptr)) == 0 ? int32_t(play) : 0;
}
// 0x409ff0: the voice's sample.
inline void* sound_voice_sample_0x409ff0(void* b) { return b ? ptr<void>(b, snd::kVSample) : nullptr; }

// ---- samples (0x28) ----------------------------------------------------------------

// A new voice of the sample from its device's slot 0 (0x40a4e0: none for a
// sample without a DirectSound buffer).
inline u8* sound_new_voice(void* sample, u32 want3d) {
    return static_cast<u8*>(vcall<void*>(ptr<u8>(sample, snd::kSDevice), 0, sample, want3d));
}
// 0x409320 (want 3D): a voice, not played: its id, 0 for none.
inline u32 sound_sample_voice_0x409320(void* s, u32 want3d) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, want3d);
    return b ? at<u32>(b, snd::kVId) : 0;
}
// 0x409350 (loop, want 3D): a voice played; its id.
inline u32 sound_sample_play_0x409350(void* s, u32 loop, u32 want3d) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, want3d);
    if (!b) return 0;
    if (at<u32>(b, snd::kVBuffer)) {
        at<u8>(b, snd::kVPending) = 1;
        at<u8>(b, snd::kVLoop) = u8(loop);
    }
    return at<u32>(b, snd::kVId);
}
// 0x409390 (volume, pitch, loop): a 2D voice with its levels, played.
inline u32 sound_sample_play2d_0x409390(void* s, float volume, float pitch, u32 loop) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, 0);
    if (!b) return 0;
    if (at<u32>(b, snd::kVBuffer)) {
        sound_voice_volume(b, volume);
        sound_voice_pitch(b, pitch);
        at<u8>(b, snd::kVPending) = 1;
        at<u8>(b, snd::kVLoop) = u8(loop);
    }
    return at<u32>(b, snd::kVId);
}
// 0x409440 (position, loop): a 3D voice there, played.
inline u32 sound_sample_play3d_0x409440(void* s, void* pos, u32 loop) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, 1);
    if (!b) return 0;
    if (at<u32>(b, snd::kVBuffer)) {
        sound_voice_position(b, pos);
        at<u8>(b, snd::kVPending) = 1;
        at<u8>(b, snd::kVLoop) = u8(loop);
    }
    return at<u32>(b, snd::kVId);
}
// 0x4094c0 (position, velocity, loop).
inline u32 sound_sample_play3d_0x4094c0(void* s, void* pos, void* vel, u32 loop) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, 1);
    if (!b) return 0;
    if (at<u32>(b, snd::kVBuffer)) {
        sound_voice_position(b, pos);
        sound_voice_velocity(b, vel);
        at<u8>(b, snd::kVPending) = 1;
        at<u8>(b, snd::kVLoop) = u8(loop);
    }
    return at<u32>(b, snd::kVId);
}
// 0x409590 (position, velocity, min and max distance, volume, pitch, loop).
inline u32 sound_sample_play3d_0x409590(void* s, void* pos, void* vel, float dmin, float dmax, float volume,
                                        float pitch, u32 loop) {
    if (!s) return 0;
    u8* b = sound_new_voice(s, 1);
    if (!b) return 0;
    if (at<u32>(b, snd::kVBuffer)) {
        sound_voice_position(b, pos);
        sound_voice_velocity(b, vel);
        sound_voice_distances(b, dmin, dmax);
        sound_voice_volume(b, volume);
        sound_voice_pitch(b, pitch);
        at<u8>(b, snd::kVPending) = 1;
        at<u8>(b, snd::kVLoop) = u8(loop);
    }
    return at<u32>(b, snd::kVId);
}
// 0x409710 (id): the sample's voice (+0x0c, next +0x10) with that id, or null.
inline void* sound_sample_find_0x409710(void* s, u32 id) {
    if (!s) return nullptr;
    for (u8* b = ptr<u8>(s, snd::kSVoices); b; b = ptr<u8>(b, snd::kVSNext))
        if (at<u32>(b, snd::kVId) == id) return b;
    return nullptr;
}
// 0x4092d0 / the start of 0x408d80: the sample's voices freed, its buffer
// released, its name freed, +0x18..+0x20 cleared.
inline void sound_sample_unload_0x4092d0(void* s) {
    while (u8* b = ptr<u8>(s, snd::kSVoices)) {
        sound_voice_free_0x409880(b);
        ::operator delete(b);
    }
    sound_detail::release(s, snd::kSBuffer);
    ::operator delete(ptr<void>(s, snd::kSName));
    at<u32>(s, snd::kSName) = 0;
    at<u32>(s, snd::kSSize) = 0;
    at<u32>(s, snd::kSRate) = 0;
}
// 0x408d80: the sample unloaded and out of its group.
inline void sound_sample_free_0x408d80(void* s) {
    sound_sample_unload_0x4092d0(s);
    sound_detail::sample_relink_0x408de0(s, nullptr);
}
// 0x408e60 (path): a WAV read into the sample. fopen "rb" (0x441104); RIFF and
// WAVE (fourccs from signed chars, big-endian); then the chunks to the file's
// end (its size taken again each time; no pad byte for odd sizes): "fmt " of 14
// bytes or more gives 18 bytes of WAVEFORMATEX (cbSize forced to 18), "data"
// its bytes. No data: false. Then the old content unloaded and, with a primary
// buffer, a static buffer made (2D: 0x14-byte description, STATIC |
// CTRLFREQUENCY | CTRLPAN | CTRLVOLUME; 3D: 0x24 bytes, STATIC | CTRL3D |
// CTRLFREQUENCY | CTRLVOLUME | MUTE3DATMAXDISTANCE | LOCDEFER), locked, filled
// and unlocked: a failed CreateSoundBuffer still returns true (a silent
// sample), a failed Lock or Unlock false. The name, data size and rate kept.
inline bool sound_sample_load_0x408e60(void* s, const char* path) {
    using namespace sound_detail;
    crt::File* f = crt::fopen(path, exe::str(0x441104));
#if __SIZEOF_POINTER__ == 4
    set_ptr(s, snd::kSFile, f);  // (natively the C library's FILE is outside the arena; nothing reads +0x24)
#endif
    if (!f) return false;
    auto fourcc = [](u8* c) {
        int32_t v = int8_t(c[0]);
        v = (v << 8) + int8_t(c[1]);
        v = (v << 8) + int8_t(c[2]);
        return (v << 8) + int8_t(c[3]);
    };
    u8 id[4];
    crt::fread(id, 4, 1, f);
    if (fourcc(id) != 0x52494646) {  // "RIFF"
        crt::fclose(f);
        return false;
    }
    u32 riff_size;
    crt::fread(&riff_size, 4, 1, f);
    crt::fread(id, 4, 1, f);
    if (fourcc(id) != 0x57415645) {  // "WAVE"
        crt::fclose(f);
        return false;
    }
    Scratch<0x14> wfx_buf;      // WAVEFORMATEX (18 bytes)
    u8* wfx = wfx_buf.get();
    u32 desc[9] = {};           // DSBUFFERDESC
    u8* data = nullptr;
    const bool is3d = at<u8>(ptr<u8>(s, snd::kSDevice), snd::kIs3D) != 0;
    desc[0] = is3d ? 0x24 : 0x14;
    desc[1] = is3d ? 0x600b2u : 0xe2u;
    desc[4] = ptr_bits(wfx);  // lpwfxFormat
    for (;;) {
        const int32_t pos = crtx::ftell(f);
        const int32_t cur = crtx::ftell(f);
        crtx::fseek(f, 0, 2);
        const int32_t end = crtx::ftell(f);
        crtx::fseek(f, cur, 0);
        if (pos >= end) break;
        const int32_t start = crtx::ftell(f);
        crt::fread(id, 4, 1, f);
        u32 size = 0;
        crt::fread(&size, 4, 1, f);
        const int32_t next = int32_t(size + u32(start) + 8);
        const int32_t tag = fourcc(id);
        if (tag == 0x64617461) {  // "data"
            data = static_cast<u8*>(::operator new(size));
            crt::fread(data, 1, size, f);
            desc[2] = size;  // dwBufferBytes
        } else if (tag == 0x666d7420 && size >= 14) {  // "fmt "
            crt::fread(wfx, 1, 0x12, f);
            at<uint16_t>(wfx, 0x10) = 0x12;
        }
        crtx::fseek(f, next, 0);
    }
    crt::fclose(f);
    at<u32>(s, snd::kSFile) = 0;
    if (!data) return false;
    while (u8* b = ptr<u8>(s, snd::kSVoices)) {
        sound_voice_free_0x409880(b);
        ::operator delete(b);
    }
    release(s, snd::kSBuffer);
    ::operator delete(ptr<void>(s, snd::kSName));
    at<u32>(s, snd::kSName) = 0, at<u32>(s, snd::kSSize) = 0, at<u32>(s, snd::kSRate) = 0;
    u8* dev = ptr<u8>(s, snd::kSDevice);
    if (at<u32>(dev, snd::kPrimary)) {
        if (com(word(dev, snd::kDs), ds::kCreateSoundBuffer, static_cast<void*>(desc), &at<u32>(s, snd::kSBuffer),
                static_cast<void*>(nullptr)) != 0) {
            ::operator delete(data);
            return true;  // the original's: a sample with no buffer, name, size or rate
        }
        u32 p1 = 0, n1 = 0, p2 = 0, n2 = 0;
        if (com(word(s, snd::kSBuffer), ds::kLock, u32(0), desc[2], &p1, &n1, &p2, &n2, u32(0)) != 0) {
            release(s, snd::kSBuffer);
            ::operator delete(data);
            return false;
        }
        crt::memcpy(ptr_from_bits<void>(p1), data, n1);
        if (com(word(s, snd::kSBuffer), ds::kUnlock, p1, n1, p2, n2) != 0) {
            release(s, snd::kSBuffer);
            ::operator delete(data);
            return false;
        }
    }
    ::operator delete(data);
    const unsigned n = crt::strlen(path) + 1;
    char* name = static_cast<char*>(::operator new(n));
    crt::memcpy(name, path, n);
    set_ptr(s, snd::kSName, name);
    at<u32>(s, snd::kSSize) = desc[2];
    at<u32>(s, snd::kSRate) = at<u32>(wfx, 4);  // nSamplesPerSec
    return true;
}
// 0x408c90 (group, format, ...): cdecl; the path formatted (vsprintf, 1 KB),
// a new sample (0x28) into the group, loaded; on failure unloaded, out of the
// group, freed: null. (The callers pass at most two strings.)
inline void* sound_load_sample_0x408c90(void* group, const char* fmt, const char* a, const char* b) {
    char path[0x400];
    crt::sprintf(path, fmt, a, b);
    u8* s = static_cast<u8*>(::operator new(0x28));
    if (s) {
        for (unsigned i = 0; i < 0x28; i += 4) at<u32>(s, i) = 0;
        sound_detail::sample_relink_0x408de0(s, group);
    }
    if (sound_sample_load_0x408e60(s, path)) return s;
    if (s) {
        sound_sample_free_0x408d80(s);
        ::operator delete(s);
    }
    return nullptr;
}
// 0x408e40 / 0x408e50: the sample's name, its data size.
inline char* sound_sample_name_0x408e40(void* s) { return ptr<char>(s, snd::kSName); }
inline int32_t sound_sample_size_0x408e50(void* s) { return at<int32_t>(s, snd::kSSize); }

// ---- sample groups (0x14) -----------------------------------------------------------

// 0x408ae0: a group's names (+0x0c: unlinked, the name freed, the entry deleted)
// and samples (+0x10: each as 0x408d80 and deleted) freed, then the group out
// of its device's list (+0x7c).
inline void sound_group_free_0x408ae0(void* o) {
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
        sound_sample_free_0x408d80(s);
        ::operator delete(s);
    }
    if (u8* n = ptr<u8>(o, 0x4)) at<u32>(n, 0x8) = at<u32>(o, 0x8);
    if (u8* p = ptr<u8>(o, 0x8)) {
        at<u32>(p, 0x4) = at<u32>(o, 0x4);
    } else if (u8* d = ptr<u8>(o, 0x0)) {
        at<u32>(d, snd::kGroups) = at<u32>(o, 0x4);
    }
    at<u32>(o, 0x8) = 0;
    at<u32>(o, 0x4) = 0;
    at<u32>(o, 0x0) = 0;
}

// ---- the devices --------------------------------------------------------------------

// 0x4088d0 / 0x40a4e0 (sample, want 3D): slot 0, a voice for the sample. The
// base: none. 2D / 3D: none for a sample without a DirectSound buffer (no id
// used); else a new voice (0x409740) with the next id (+0x64).
inline void* PUX_THISCALL sound_new_voice_none_0x4088d0(void*, void*, u32) { return nullptr; }
inline void* PUX_THISCALL sound_new_voice_0x40a4e0(void* d, void* sample, u32 want3d) {
    if (!at<u32>(sample, snd::kSBuffer)) return nullptr;
    u8* b = static_cast<u8*>(::operator new(0x60));
    if (b) sound_voice_ctor_0x409740(b, sample, want3d);
    at<u32>(b, snd::kVId) = at<u32>(d, snd::kNextId);  // (a failed new writes to 0x18, as the original)
    at<u32>(d, snd::kNextId) = at<u32>(d, snd::kNextId) + 1;
    return b;
}
// 0x4086f0 (window): slot 1 of the base: true.
inline bool PUX_THISCALL sound_init_none_0x4086f0(void*, void*) { return true; }
// 0x408700: slot 2 of the base: every group (0x408ae0's body) and voice freed.
inline void PUX_THISCALL sound_shutdown_base_0x408700(void* d) {
    while (u8* o = ptr<u8>(d, snd::kGroups)) {
        sound_group_free_0x408ae0(o);
        ::operator delete(o);
    }
    while (u8* b = ptr<u8>(d, snd::kVoices)) {
        sound_voice_free_0x409880(b);
        ::operator delete(b);
    }
}
// 0x40a1c0: slot 2 of 2D / 3D: the primary buffer and IDirectSound released
// (the listener +0x88 never is), then the base's (whose voices are released
// after the IDirectSound).
inline void PUX_THISCALL sound_shutdown_0x40a1c0(void* d) {
    sound_detail::release(d, snd::kPrimary);
    sound_detail::release(d, snd::kDs);
    sound_shutdown_base_0x408700(d);
}
// 0x4088e0: slot 3 of the base, the start of 2D's and 3D's: false without the
// IDirectSound or the primary buffer; else each voice updated (0x409910), then
// freed when it has no DirectSound buffer, or, neither held nor halted,
// GetStatus fails or no longer reports it playing (real playback time decides:
// docs/replay.md, 4.12). The master levels' marks cleared.
template <class X>
inline bool sound_update_base_0x4088e0(void* d) {
    using namespace sound_detail;
    if (!at<u32>(d, snd::kDs) || !at<u32>(d, snd::kPrimary)) return false;
    for (u8* b = ptr<u8>(d, snd::kVoices); b;) {
        u8* next = ptr<u8>(b, snd::kVNext);
        sound_voice_update_0x409910<X>(b);
        bool free = true;
        if (const u32 w = word(b, snd::kVBuffer)) {
            if (at<u8>(b, snd::kVHold) || at<u8>(b, snd::kVHalted)) {
                free = false;
            } else {
                u32 status = 0;
                free = com(w, ds::kGetStatus, &status) != 0 || !(status & 1);
            }
        }
        if (free) {
            sound_voice_free_0x409880(b);
            ::operator delete(b);
        }
        b = next;
    }
    at<u8>(d, snd::kVolumeDirty) = 0;
    at<u8>(d, snd::kPitchDirty) = 0;
    return true;
}
// 0x40a200: slot 3 of 2D: the base's, then the listener's marks cleared.
template <class X>
inline bool sound_update2d_0x40a200(void* d) {
    if (!sound_update_base_0x4088e0<X>(d)) return false;
    at<u8>(d, snd::kVelDirty) = 0, at<u8>(d, snd::kRotDirty) = 0, at<u8>(d, snd::kPosDirty) = 0;
    return true;
}
// 0x40a540: slot 3 of 3D: the base's, then the listener's changed position,
// orientation (front: row 2, top: row 1) and velocity (deferred), its marks
// cleared, and CommitDeferredSettings every frame.
template <class X>
inline bool sound_update3d_0x40a540(void* d) {
    using namespace sound_detail;
    if (!sound_update_base_0x4088e0<X>(d)) return false;
    const auto f = [d](unsigned off) { return at<float>(d, off); };
    if (at<u8>(d, snd::kPosDirty))
        com(word(d, snd::kListener), ds::kListenerSetPosition, f(0x14), f(0x18), f(0x1c), u32(1));
    if (at<u8>(d, snd::kRotDirty))
        com(word(d, snd::kListener), ds::kSetOrientation, f(0x3c), f(0x40), f(0x44), f(0x30), f(0x34), f(0x38), u32(1));
    if (at<u8>(d, snd::kVelDirty))
        com(word(d, snd::kListener), ds::kListenerSetVelocity, f(0x50), f(0x54), f(0x58), u32(1));
    at<u8>(d, snd::kVelDirty) = 0, at<u8>(d, snd::kRotDirty) = 0, at<u8>(d, snd::kPosDirty) = 0;
    com(word(d, snd::kListener), ds::kCommitDeferredSettings);
    return true;
}
// 0x408970 / 0x408990 (level): slots 4 and 5, the master volume +0x0c / pitch
// +0x10 and its mark, when it changed (not equal: unordered too).
inline void PUX_THISCALL sound_volume_0x408970(void* d, float v) {
    if (at<float>(d, snd::kVolume) == v) return;
    at<u8>(d, snd::kVolumeDirty) = 1;
    at<float>(d, snd::kVolume) = v;
}
inline void PUX_THISCALL sound_pitch_0x408990(void* d, float v) {
    if (at<float>(d, snd::kPitch) == v) return;
    at<u8>(d, snd::kPitchDirty) = 1;
    at<float>(d, snd::kPitch) = v;
}
// 0x4089b0 (CcPosition*): slot 6, the listener's position (4 dwords) when x, y
// or z changed; 0x408a30 (velocity): slot 7, 3 dwords to +0x50.
inline void PUX_THISCALL sound_listener_position_0x4089b0(void* d, void* p) {
    if (at<float>(d, 0x14) == at<float>(p, 0) && at<float>(d, 0x18) == at<float>(p, 4) && at<float>(d, 0x1c) == at<float>(p, 8)) return;
    for (unsigned i = 0; i < 0x10; i += 4) at<u32>(d, 0x14 + i) = at<u32>(p, i);
    at<u8>(d, snd::kPosDirty) = 1;
}
inline void PUX_THISCALL sound_listener_velocity_0x408a30(void* d, void* v) {
    if (at<float>(d, 0x50) == at<float>(v, 0) && at<float>(d, 0x54) == at<float>(v, 4) && at<float>(d, 0x58) == at<float>(v, 8)) return;
    for (unsigned i = 0; i < 0xc; i += 4) at<u32>(d, 0x50 + i) = at<u32>(v, i);
    at<u8>(d, snd::kVelDirty) = 1;
}
// 0x408a00 (CcMatrixRot*): slot 8, the listener's rotation (0x2c bytes) unless
// equal (CcMatrixRot::operator==).
inline void PUX_THISCALL sound_listener_rotation_0x408a00(void* d, void* r) {
    if (reinterpret_cast<CcMatrixRot*>(&at<u8>(d, snd::kListenerRot))->operator==(*static_cast<CcMatrixRot*>(r))) return;
    for (unsigned i = 0; i < 0x2c; i += 4) at<u32>(d, snd::kListenerRot + i) = at<u32>(r, i);
    at<u8>(d, snd::kRotDirty) = 1;
}
// 0x4087c0: slot 9, a new group (0x14: +0x00 the device, +0x04 next, +0x08
// prev, +0x0c its names, +0x10 its samples), the name "." (0x441100) added
// (0x408be0: vsprintf, skipped when the group has it, _stricmp; entries 0x10:
// +0x00 next, +0x04 prev, +0x08 the group, +0x0c the strdup'd name, at the
// tail), at the head of the device's list +0x7c.
inline void* PUX_THISCALL sound_new_group_0x4087c0(void* d) {
    u8* o = static_cast<u8*>(::operator new(0x14));
    if (!o) return nullptr;
    for (unsigned i = 0; i < 0x14; i += 4) at<u32>(o, i) = 0;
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
    set_ptr(o, 0x0, d);
    if (d) {
        at<u32>(o, 0x4) = at<u32>(d, snd::kGroups);
        if (u8* h = ptr<u8>(d, snd::kGroups)) set_ptr(h, 0x8, o);
        set_ptr(d, snd::kGroups, o);
    }
    return o;
}
// 0x408850 (id): the device's voice (+0x78, next +0x04) with that id, or null.
inline void* sound_find_0x408850(void* d, u32 id) {
    for (u8* b = ptr<u8>(d, snd::kVoices); b; b = ptr<u8>(b, snd::kVNext))
        if (at<u32>(b, snd::kVId) == id) return b;
    return nullptr;
}
// 0x408880 (prev): the device's next voice (+0x78 first, next +0x04).
inline void* sound_next_0x408880(void* d, void* prev) {
    if (!d) return nullptr;
    return prev ? ptr<void>(prev, snd::kVNext) : ptr<void>(d, snd::kVoices);
}

// The primary buffer's format (0x40a020, 0x40a240): PCM, stereo, 22,050 Hz,
// 16-bit (cbSize 18, as every WAVEFORMATEX of the game).
inline void sound_primary_format(u8* wfx) {
    for (unsigned i = 0; i < 0x14; ++i) wfx[i] = 0;
    at<uint16_t>(wfx, 0x0) = 1;          // wFormatTag
    at<uint16_t>(wfx, 0x2) = 2;          // nChannels
    at<u32>(wfx, 0x4) = 0x5622;     // nSamplesPerSec
    at<u32>(wfx, 0x8) = 0x15888;    // nAvgBytesPerSec
    at<uint16_t>(wfx, 0xc) = 4;          // nBlockAlign
    at<uint16_t>(wfx, 0xe) = 0x10;       // wBitsPerSample
    at<uint16_t>(wfx, 0x10) = 0x12;      // cbSize
}
// 0x40a020 (window): slot 1 of 2D: shut down (slot 2), the base's init, then
// DirectSoundCreate (failing: false); the cooperative level EXCLUSIVE, else
// PRIORITY (both failing: shut down, false); SetSpeakerConfig(STEREO | WIDE)
// unchecked; the primary buffer (PRIMARYBUFFER; failing: shut down, false), its
// format and a looping Play unchecked: true.
inline bool PUX_THISCALL sound_init2d_0x40a020(void* d, void* wnd) {
    using namespace sound_detail;
    vcall(d, 2);
    if (!sound_init_none_0x4086f0(d, wnd)) return false;
    if (!ok(sys::ds_create(&at<u32>(d, snd::kDs)))) return false;
    if (!ok(com(word(d, snd::kDs), ds::kSetCooperativeLevel, wnd, u32(3))) &&
        !ok(com(word(d, snd::kDs), ds::kSetCooperativeLevel, wnd, u32(2)))) {
        vcall(d, 2);
        return false;
    }
    com(word(d, snd::kDs), ds::kSetSpeakerConfig, u32(0x140004));
    u32 desc[9] = {};
    desc[0] = 0x14;
    desc[1] = 1;  // DSBCAPS_PRIMARYBUFFER
    if (!ok(com(word(d, snd::kDs), ds::kCreateSoundBuffer, static_cast<void*>(desc), &at<u32>(d, snd::kPrimary),
                static_cast<void*>(nullptr)))) {
        vcall(d, 2);
        return false;
    }
    u8 wfx[0x14];
    sound_primary_format(wfx);
    com(word(d, snd::kPrimary), ds::kSetFormat, static_cast<void*>(wfx));
    com(word(d, snd::kPrimary), ds::kPlay, u32(0), u32(0), u32(1));
    return true;
}
// 0x40a240 (window): slot 1 of 3D: as 2D's, with GetCaps (failing: shut down,
// false; the free hardware 3D and mixing static buffers kept at +0x70, +0x74)
// before the cooperative level, SetSpeakerConfig(SURROUND), a 0x24-byte
// primary description (PRIMARYBUFFER | CTRL3D), then the listener
// (QueryInterface; failing: shut down, false) with the rolloff, Doppler and
// distance factors 1.0 (deferred), and an update (slot 3) to commit them.
inline bool PUX_THISCALL sound_init3d_0x40a240(void* d, void* wnd) {
    using namespace sound_detail;
    vcall(d, 2);
    if (!sound_init_none_0x4086f0(d, wnd)) return false;
    if (!ok(sys::ds_create(&at<u32>(d, snd::kDs)))) return false;
    u32 caps[0x18] = {};
    caps[0] = 0x60;
    if (!ok(com(word(d, snd::kDs), ds::kGetCaps, static_cast<void*>(caps)))) {
        vcall(d, 2);
        return false;
    }
    at<u32>(d, snd::kFreeHw3D) = caps[0x3c / 4];   // dwFreeHw3DStaticBuffers
    at<u32>(d, snd::kFreeHwMix) = caps[0x24 / 4];  // dwFreeHwMixingStaticBuffers
    if (!ok(com(word(d, snd::kDs), ds::kSetCooperativeLevel, wnd, u32(3))) &&
        !ok(com(word(d, snd::kDs), ds::kSetCooperativeLevel, wnd, u32(2)))) {
        vcall(d, 2);
        return false;
    }
    com(word(d, snd::kDs), ds::kSetSpeakerConfig, u32(5));
    u32 desc[9] = {};
    desc[0] = 0x24;
    desc[1] = 0x11;  // DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D
    if (!ok(com(word(d, snd::kDs), ds::kCreateSoundBuffer, static_cast<void*>(desc), &at<u32>(d, snd::kPrimary),
                static_cast<void*>(nullptr)))) {
        vcall(d, 2);
        return false;
    }
    u8 wfx[0x14];
    sound_primary_format(wfx);
    com(word(d, snd::kPrimary), ds::kSetFormat, static_cast<void*>(wfx));
    com(word(d, snd::kPrimary), ds::kPlay, u32(0), u32(0), u32(1));
    if (!ok(com(word(d, snd::kPrimary), ds::kQueryInterface, exe::ptr<const void>(ds::kIID3DListener),
                &at<u32>(d, snd::kListener)))) {
        vcall(d, 2);
        return false;
    }
    com(word(d, snd::kListener), ds::kSetRolloffFactor, 1.0f, u32(1));
    com(word(d, snd::kListener), ds::kSetDopplerFactor, 1.0f, u32(1));
    com(word(d, snd::kListener), ds::kSetDistanceFactor, 1.0f, u32(1));
    vcall<bool>(d, 3);
    return true;
}

// 0x408590 (game): the base constructor: the listener at 0 (CcPosition, then
// cleared) with its rotation reset, levels 1.0, voice ids from 1, no lists.
inline void* sound_base_ctor_0x408590(void* d, Game* g) {
    set_ptr(d, snd::kGame, g);
    set_vtable(d, sound_vt::base());
    at<u8>(d, 0x4) = 0, at<u8>(d, 0x5) = 0, at<u8>(d, 0x6) = 0;
    at<float>(d, snd::kVolume) = 1.0f;
    at<float>(d, snd::kPitch) = 1.0f;
    for (unsigned off = 0x14; off <= 0x20; off += 4) at<u32>(d, off) = 0;
    at<u32>(d, 0x50) = 0, at<u32>(d, 0x54) = 0, at<u32>(d, 0x58) = 0;
    reinterpret_cast<CcMatrixRot*>(&at<u8>(d, snd::kListenerRot))->Reset();
    for (unsigned off = 0x5c; off <= 0x60; ++off) at<u8>(d, off) = 0;
    at<u32>(d, snd::kNextId) = 1;
    for (unsigned off = 0x68; off <= 0x84; off += 4) at<u32>(d, off) = 0;
    return d;
}
// 0x40a000 / 0x40a220 (game): SoundDevice2D / SoundDevice3D: the base, the
// class's vtable, +0x05 = 0 / 1.
inline void* sound_ctor2d_0x40a000(void* d, Game* g) {
    sound_base_ctor_0x408590(d, g);
    set_vtable(d, sound_vt::two_d());
    at<u8>(d, snd::kIs3D) = 0;
    return d;
}
inline void* sound_ctor3d_0x40a220(void* d, Game* g) {
    sound_base_ctor_0x408590(d, g);
    set_vtable(d, sound_vt::three_d());
    at<u8>(d, snd::kIs3D) = 1;
    return d;
}
// 0x408620: the destructor body: the base's vtable, then as 0x408700 (no
// DirectSound object released).
inline void sound_dtor_0x408620(void* d) {
    set_vtable(d, sound_vt::base());
    sound_shutdown_base_0x408700(d);
}

}  // namespace pux::game
