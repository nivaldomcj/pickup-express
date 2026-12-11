// DirectSound 7 emulated for the native game (milestone 5.4; docs/game/sound.md
// "5. The native backend"): the IDirectSound, its buffers (primary and
// static secondary ones, with duplicates sharing their data), their
// IDirectSound3DBuffer and the primary's IDirectSound3DListener, as COM-shaped
// objects in the arena (the game keeps their 32-bit words), and a software
// mixer the native program's audio thread pulls from (sound_mix; SDL in
// src/game_main/main.cpp, which keeps this library free of SDL).
//
// What the game calls is implemented (docs/game/sound.md lists it); other slots
// answer E_NOTIMPL. The mixing follows DirectSound's documented model, not a
// measurement of XP's mixer:
//   - volume and pan in hundredths of a decibel (gain 10^(v/2000); a positive
//     pan attenuates the left channel, a negative one the right)
//   - frequency 0 = the buffer's own rate; resampled linearly
//   - 3D (mode NORMAL or HEADRELATIVE): inverse-distance rolloff from the min
//     distance, held at the max distance or muted there
//     (DSBCAPS_MUTE3DATMAXDISTANCE, which the game's buffers have); a pan from
//     the direction's component on the listener's right axis (top x front,
//     DirectSound's left-handed axes); Doppler from the source's and the
//     listener's velocities along the direction (speed of sound 343 units/s:
//     distance factor 1 = metres), clamped to 1/4..4
//   - DS3D_DEFERRED settings wait for CommitDeferredSettings
//   - the focus (ROADMAP 10.9): the game's buffers have neither
//     DSBCAPS_GLOBALFOCUS nor DSBCAPS_STICKYFOCUS (src/game/sound.h), so while
//     another window has the focus they are muted: they keep playing (their
//     positions move, GetStatus says playing) and are not heard. The CD music
//     (MCI, sys_cd.cpp) is not DirectSound's and keeps playing aloud
// The game's own volumes, pans and frequencies come from its sound engine
// (src/game/sound.h) exactly as the original's.
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#include "cc/ptr32.h"
#include "game/sys.h"

namespace pux::pue1::game::sys {
namespace {
namespace dsound {

using Hr = int32_t;
constexpr Hr kOk = 0;
constexpr Hr kNotImpl = int32_t(0x80004001u);      // E_NOTIMPL
constexpr Hr kNoInterface = int32_t(0x80004002u);  // E_NOINTERFACE
constexpr Hr kInvalidParam = int32_t(0x80070057u);  // DSERR_INVALIDPARAM
constexpr Hr kNoDriver = int32_t(0x88780078u);     // DSERR_NODRIVER
constexpr Hr kInvalidCall = int32_t(0x88780032u);  // DSERR_INVALIDCALL
constexpr u32 kIID3DBuffer = 0x279afa86u, kIID3DListener = 0x279afa84u;  // their first dwords
constexpr u32 kPrimary = 0x1, kCtrl3D = 0x10, kMute3DAtMax = 0x20000;      // DSBCAPS_*
constexpr u32 kModeNormal = 0, kModeHeadRelative = 1, kModeDisable = 2;
constexpr float kSpeedOfSound = 343.0f;

std::mutex g_mutex;  // the game's thread (the methods) against the audio thread (sound_mix)
int g_rate = 0;      // the output's rate; 0: no output (DirectSoundCreate fails)
bool g_focused = true;  // the window has the focus; without it the buffers are muted (sound_focus)

struct Data {  // a static buffer's bytes, shared by its duplicates
    u8* bytes;
    u32 size;
    int refs;
};
struct Params3D {
    float pos[3], vel[3], min, max;
    u32 mode;
};
struct Buffer3D;
struct Buffer {
    u32 vtable;  // +0x00: the word of kBufVtable
    int refs;
    u32 flags;
    Data* data;
    u32 rate, block;    // the format's nSamplesPerSec, nBlockAlign
    uint16_t channels, bits;
    u32 freq;           // 0: the format's rate
    int32_t volume, pan;
    bool playing, looping;
    double pos;         // the play position in sample frames
    Params3D cur, next; // 3D: in effect, and set with DS3D_DEFERRED
    Buffer3D* b3d;
};
struct Buffer3D {
    u32 vtable;  // the word of k3DVtable
    Buffer* buf;
};
struct ListenerParams {
    float pos[3], vel[3], front[3], top[3], distance, doppler, rolloff;
};
struct Listener {
    u32 vtable;  // the word of kListenerVtable
    ListenerParams cur, next;
};
struct DirectSound {
    u32 vtable;  // the word of kDsVtable
    int refs;
};

std::vector<Buffer*> g_buffers;  // the secondary buffers alive (mixed)
Listener* g_listener = nullptr;
DirectSound* g_ds = nullptr;

template <class T>
u32 word(T* p) { return pux::cc::ptr_bits(p); }
template <class T>
T* from(u32 w) { return pux::cc::ptr_from_bits<T>(w); }

const ListenerParams kListenerDefault = {{0, 0, 0}, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1.0f, 1.0f, 1.0f};
const Params3D k3DDefault = {{0, 0, 0}, {0, 0, 0}, 1.0f, 1e9f, kModeNormal};

Hr PUX_STDCALL not_impl(void*) { return kNotImpl; }

// ---- IDirectSoundBuffer ----
extern void* const kBufVtable[21];
extern void* const k3DVtable[21];
extern void* const kListenerVtable[18];

Buffer* new_buffer(u32 flags) {
    Buffer* b = new Buffer{};
    b->vtable = word(const_cast<void**>(kBufVtable));
    b->refs = 1;
    b->flags = flags;
    b->cur = b->next = k3DDefault;
    return b;
}
void free_buffer(Buffer* b) {
    if (Data* d = b->data; d && --d->refs == 0) {
        ::operator delete(d->bytes);
        delete d;
    }
    for (auto it = g_buffers.begin(); it != g_buffers.end(); ++it)
        if (*it == b) {
            g_buffers.erase(it);
            break;
        }
    delete b->b3d;
    delete b;
}
u32 PUX_STDCALL buf_add_ref(Buffer* b) {
    std::lock_guard lock(g_mutex);
    return u32(++b->refs);
}
u32 PUX_STDCALL buf_release(Buffer* b) {
    std::lock_guard lock(g_mutex);
    const int n = --b->refs;
    if (n == 0) free_buffer(b);
    return u32(n > 0 ? n : 0);
}
Hr PUX_STDCALL buf_query(Buffer* b, const void* iid, u32* out) {
    std::lock_guard lock(g_mutex);
    u32 first;
    std::memcpy(&first, iid, 4);
    if (first == kIID3DBuffer && (b->flags & kCtrl3D) && !(b->flags & kPrimary)) {
        if (!b->b3d) b->b3d = new Buffer3D{word(const_cast<void**>(k3DVtable)), b};
        ++b->refs;
        *out = word(b->b3d);
        return kOk;
    }
    if (first == kIID3DListener && (b->flags & kCtrl3D) && (b->flags & kPrimary)) {
        if (!g_listener) {
            g_listener = new Listener{};
            g_listener->vtable = word(const_cast<void**>(kListenerVtable));
            g_listener->cur = g_listener->next = kListenerDefault;
        }
        *out = word(g_listener);
        return kOk;
    }
    *out = 0;
    return kNoInterface;
}
Hr PUX_STDCALL buf_position(Buffer* b, u32* play, u32* write) {
    std::lock_guard lock(g_mutex);
    const u32 p = b->data ? u32(b->pos) * b->block : 0;
    if (play) *play = p;
    if (write) *write = p;
    return kOk;
}
Hr PUX_STDCALL buf_status(Buffer* b, u32* status) {
    std::lock_guard lock(g_mutex);
    *status = b->playing ? (b->looping ? 0x5u : 0x1u) : 0u;  // DSBSTATUS_PLAYING | DSBSTATUS_LOOPING
    return kOk;
}
Hr PUX_STDCALL buf_lock(Buffer* b, u32 offset, u32 bytes, u32* p1, u32* n1, u32* p2, u32* n2, u32 flags) {
    std::lock_guard lock(g_mutex);
    if (!b->data) return kInvalidCall;
    const u32 size = b->data->size;
    if (flags & 2) offset = 0, bytes = size;  // DSBLOCK_ENTIREBUFFER
    if (offset >= size || bytes > size) return kInvalidParam;
    const u32 first = bytes < size - offset ? bytes : size - offset;
    *p1 = word(b->data->bytes + offset);
    *n1 = first;
    if (p2) *p2 = first < bytes ? word(b->data->bytes) : 0;
    if (n2) *n2 = bytes - first;
    return kOk;
}
Hr PUX_STDCALL buf_unlock(Buffer*, u32, u32, u32, u32) { return kOk; }
Hr PUX_STDCALL buf_play(Buffer* b, u32, u32, u32 flags) {
    std::lock_guard lock(g_mutex);
    if (!(b->flags & kPrimary)) {
        b->playing = true;
        b->looping = (flags & 1) != 0;  // DSBPLAY_LOOPING
    }
    return kOk;
}
Hr PUX_STDCALL buf_set_position(Buffer* b, u32 bytes) {
    std::lock_guard lock(g_mutex);
    if (b->data) b->pos = double(bytes / b->block);
    return kOk;
}
Hr PUX_STDCALL buf_set_format(Buffer* b, const void*) { return b->flags & kPrimary ? kOk : kInvalidCall; }
Hr PUX_STDCALL buf_set_volume(Buffer* b, int32_t v) {
    if (v < -10000 || v > 0) return kInvalidParam;
    std::lock_guard lock(g_mutex);
    b->volume = v;
    return kOk;
}
Hr PUX_STDCALL buf_set_pan(Buffer* b, int32_t v) {
    if (v < -10000 || v > 10000) return kInvalidParam;
    std::lock_guard lock(g_mutex);
    b->pan = v;
    return kOk;
}
Hr PUX_STDCALL buf_set_frequency(Buffer* b, u32 f) {
    if (f != 0 && (f < 100 || f > 100000)) return kInvalidParam;
    std::lock_guard lock(g_mutex);
    b->freq = f;
    return kOk;
}
Hr PUX_STDCALL buf_stop(Buffer* b) {
    std::lock_guard lock(g_mutex);
    b->playing = false;
    return kOk;
}
Hr PUX_STDCALL buf_restore(Buffer*) { return kOk; }

// ---- IDirectSound3DBuffer (DS3D_DEFERRED: the next set, applied at CommitDeferredSettings) ----
u32 PUX_STDCALL b3d_add_ref(Buffer3D* p) { return buf_add_ref(p->buf); }
u32 PUX_STDCALL b3d_release(Buffer3D* p) { return buf_release(p->buf); }
Hr PUX_STDCALL b3d_query(Buffer3D* p, const void* iid, u32* out) { return buf_query(p->buf, iid, out); }
template <class F>
Hr b3d_set(Buffer3D* p, u32 apply, F f) {
    std::lock_guard lock(g_mutex);
    f(p->buf->next);
    if (!apply) f(p->buf->cur);  // DS3D_IMMEDIATE
    return kOk;
}
Hr PUX_STDCALL b3d_set_max(Buffer3D* p, float v, u32 apply) {
    return b3d_set(p, apply, [v](Params3D& q) { q.max = v; });
}
Hr PUX_STDCALL b3d_set_min(Buffer3D* p, float v, u32 apply) {
    return b3d_set(p, apply, [v](Params3D& q) { q.min = v; });
}
Hr PUX_STDCALL b3d_set_mode(Buffer3D* p, u32 mode, u32 apply) {
    if (mode > kModeDisable) return kInvalidParam;
    return b3d_set(p, apply, [mode](Params3D& q) { q.mode = mode; });
}
Hr PUX_STDCALL b3d_set_position(Buffer3D* p, float x, float y, float z, u32 apply) {
    return b3d_set(p, apply, [&](Params3D& q) { q.pos[0] = x, q.pos[1] = y, q.pos[2] = z; });
}
Hr PUX_STDCALL b3d_set_velocity(Buffer3D* p, float x, float y, float z, u32 apply) {
    return b3d_set(p, apply, [&](Params3D& q) { q.vel[0] = x, q.vel[1] = y, q.vel[2] = z; });
}

// ---- IDirectSound3DListener ----
u32 PUX_STDCALL lis_add_ref(Listener*) { return 1; }
u32 PUX_STDCALL lis_release(Listener*) { return 0; }  // kept for the program's life (the game never releases it)
Hr PUX_STDCALL lis_query(Listener* l, const void*, u32* out) {
    *out = word(l);
    return kOk;
}
template <class F>
Hr lis_set(Listener* l, u32 apply, F f) {
    std::lock_guard lock(g_mutex);
    f(l->next);
    if (!apply) f(l->cur);
    return kOk;
}
Hr PUX_STDCALL lis_set_distance(Listener* l, float v, u32 apply) {
    return lis_set(l, apply, [v](ListenerParams& p) { p.distance = v; });
}
Hr PUX_STDCALL lis_set_doppler(Listener* l, float v, u32 apply) {
    return lis_set(l, apply, [v](ListenerParams& p) { p.doppler = v; });
}
Hr PUX_STDCALL lis_set_rolloff(Listener* l, float v, u32 apply) {
    return lis_set(l, apply, [v](ListenerParams& p) { p.rolloff = v; });
}
Hr PUX_STDCALL lis_set_orientation(Listener* l, float fx, float fy, float fz, float tx, float ty, float tz, u32 apply) {
    return lis_set(l, apply, [&](ListenerParams& p) {
        p.front[0] = fx, p.front[1] = fy, p.front[2] = fz;
        p.top[0] = tx, p.top[1] = ty, p.top[2] = tz;
    });
}
Hr PUX_STDCALL lis_set_position(Listener* l, float x, float y, float z, u32 apply) {
    return lis_set(l, apply, [&](ListenerParams& p) { p.pos[0] = x, p.pos[1] = y, p.pos[2] = z; });
}
Hr PUX_STDCALL lis_set_velocity(Listener* l, float x, float y, float z, u32 apply) {
    return lis_set(l, apply, [&](ListenerParams& p) { p.vel[0] = x, p.vel[1] = y, p.vel[2] = z; });
}
Hr PUX_STDCALL lis_commit(Listener* l) {
    std::lock_guard lock(g_mutex);
    l->cur = l->next;
    for (Buffer* b : g_buffers) b->cur = b->next;
    return kOk;
}

// ---- IDirectSound ----
u32 PUX_STDCALL ds_add_ref(DirectSound* d) {
    std::lock_guard lock(g_mutex);
    return u32(++d->refs);
}
u32 PUX_STDCALL ds_release(DirectSound* d) {
    std::lock_guard lock(g_mutex);
    return u32(d->refs > 0 ? --d->refs : 0);  // the buffers live on until their own Release (the game's order)
}
Hr PUX_STDCALL ds_create_buffer(DirectSound*, const void* desc, u32* out, void*) {
    const u32* d = static_cast<const u32*>(desc);  // DSBUFFERDESC: size, flags, bytes, reserved, lpwfxFormat
    if (d[0] != 0x14 && d[0] != 0x24) return kInvalidParam;
    const u32 flags = d[1];
    std::lock_guard lock(g_mutex);
    if (flags & kPrimary) {
        *out = word(new_buffer(flags));
        return kOk;
    }
    const u8* wfx = from<const u8>(d[4]);
    if (!wfx || d[2] == 0) return kInvalidParam;
    uint16_t tag, channels, block, bits;
    u32 rate;
    std::memcpy(&tag, wfx, 2);
    std::memcpy(&channels, wfx + 2, 2);
    std::memcpy(&rate, wfx + 4, 4);
    std::memcpy(&block, wfx + 12, 2);
    std::memcpy(&bits, wfx + 14, 2);
    if (tag != 1 || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) || block != channels * bits / 8 || !rate)
        return kInvalidParam;
    Buffer* b = new_buffer(flags);
    b->data = new Data{static_cast<u8*>(::operator new(d[2])), d[2], 1};
    std::memset(b->data->bytes, bits == 8 ? 0x80 : 0, d[2]);
    b->rate = rate, b->block = block, b->channels = channels, b->bits = bits;
    g_buffers.push_back(b);
    *out = word(b);
    return kOk;
}
Hr PUX_STDCALL ds_caps(DirectSound*, void* caps) {
    u32* c = static_cast<u32*>(caps);
    if (c[0] != 0x60) return kInvalidParam;
    std::memset(c + 1, 0, 0x5c);
    c[1] = 0x1 | 0x4 | 0x8 | 0x10 | 0x20 | 0x40 | 0x400 | 0x800;  // continuous rate, mono, stereo, 8/16-bit (primary and secondary)
    c[2] = 100, c[3] = 100000;                                     // the secondary rates' range
    return kOk;                                                    // no hardware buffers: everything in software
}
Hr PUX_STDCALL ds_duplicate(DirectSound*, u32 original, u32* out) {
    std::lock_guard lock(g_mutex);
    Buffer* o = from<Buffer>(original);
    if (!o || !o->data) return kInvalidParam;
    Buffer* b = new_buffer(o->flags);
    b->data = o->data, ++o->data->refs;
    b->rate = o->rate, b->block = o->block, b->channels = o->channels, b->bits = o->bits;
    b->freq = o->freq, b->volume = o->volume, b->pan = o->pan;
    g_buffers.push_back(b);
    *out = word(b);
    return kOk;
}
Hr PUX_STDCALL ds_cooperative(DirectSound*, void*, u32) { return kOk; }
Hr PUX_STDCALL ds_speakers(DirectSound*, u32) { return kOk; }

#define PUX_F(f) reinterpret_cast<void*>(&f)
void* const kDsVtable[11] = {PUX_F(not_impl),        PUX_F(ds_add_ref), PUX_F(ds_release),     PUX_F(ds_create_buffer),
                             PUX_F(ds_caps),         PUX_F(ds_duplicate), PUX_F(ds_cooperative), PUX_F(not_impl),
                             PUX_F(not_impl),        PUX_F(ds_speakers),  PUX_F(not_impl)};
void* const kBufVtable[21] = {PUX_F(buf_query),       PUX_F(buf_add_ref),   PUX_F(buf_release),  PUX_F(not_impl),
                              PUX_F(buf_position),    PUX_F(not_impl),      PUX_F(not_impl),     PUX_F(not_impl),
                              PUX_F(not_impl),        PUX_F(buf_status),    PUX_F(not_impl),     PUX_F(buf_lock),
                              PUX_F(buf_play),        PUX_F(buf_set_position), PUX_F(buf_set_format), PUX_F(buf_set_volume),
                              PUX_F(buf_set_pan),     PUX_F(buf_set_frequency), PUX_F(buf_stop), PUX_F(buf_unlock),
                              PUX_F(buf_restore)};
void* const k3DVtable[21] = {PUX_F(b3d_query),  PUX_F(b3d_add_ref), PUX_F(b3d_release), PUX_F(not_impl),
                             PUX_F(not_impl),   PUX_F(not_impl),    PUX_F(not_impl),    PUX_F(not_impl),
                             PUX_F(not_impl),   PUX_F(not_impl),    PUX_F(not_impl),    PUX_F(not_impl),
                             PUX_F(not_impl),   PUX_F(not_impl),    PUX_F(not_impl),    PUX_F(not_impl),
                             PUX_F(b3d_set_max), PUX_F(b3d_set_min), PUX_F(b3d_set_mode), PUX_F(b3d_set_position),
                             PUX_F(b3d_set_velocity)};
void* const kListenerVtable[18] = {PUX_F(lis_query),        PUX_F(lis_add_ref),      PUX_F(lis_release),
                                   PUX_F(not_impl),         PUX_F(not_impl),         PUX_F(not_impl),
                                   PUX_F(not_impl),         PUX_F(not_impl),         PUX_F(not_impl),
                                   PUX_F(not_impl),         PUX_F(not_impl),         PUX_F(lis_set_distance),
                                   PUX_F(lis_set_doppler),  PUX_F(lis_set_orientation), PUX_F(lis_set_position),
                                   PUX_F(lis_set_rolloff),  PUX_F(lis_set_velocity), PUX_F(lis_commit)};
#undef PUX_F

// ---- the mixer ----
float db(int32_t hundredths) { return hundredths <= -10000 ? 0.0f : std::pow(10.0f, float(hundredths) / 2000.0f); }
float sample(const Buffer* b, u32 frame, unsigned ch) {
    const u8* p = b->data->bytes + frame * b->block + (b->channels == 2 ? ch : 0) * (b->bits / 8);
    if (b->bits == 8) return (float(*p) - 128.0f) / 128.0f;
    int16_t v;
    std::memcpy(&v, p, 2);
    return float(v) / 32768.0f;
}
float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// One buffer's gains and rate factor from its 3D parameters and the listener's.
void spatialize(const Buffer* b, float& left, float& right, double& rate) {
    const Params3D& p = b->cur;
    if (!(b->flags & kCtrl3D) || p.mode == kModeDisable) return;
    const ListenerParams& l = g_listener ? g_listener->cur : kListenerDefault;
    float rel[3];
    for (int i = 0; i < 3; ++i) rel[i] = p.mode == kModeHeadRelative ? p.pos[i] : p.pos[i] - l.pos[i];
    const float units = std::sqrt(dot(rel, rel));
    const float dist = units * l.distance;
    float gain = 1.0f;
    if (dist >= p.max && (b->flags & kMute3DAtMax)) {
        gain = 0.0f;
    } else {
        const float d = dist < p.max ? dist : p.max;
        if (d > p.min && p.min > 0) gain = p.min / (p.min + l.rolloff * (d - p.min));
    }
    float s = 0.0f;  // -1 left .. 1 right
    if (units > 1e-6f) {
        float u[3] = {rel[0] / units, rel[1] / units, rel[2] / units};
        if (p.mode != kModeHeadRelative) {
            const float* t = l.top;
            const float* f = l.front;
            float r[3] = {t[1] * f[2] - t[2] * f[1], t[2] * f[0] - t[0] * f[2], t[0] * f[1] - t[1] * f[0]};
            const float n = std::sqrt(dot(r, r));
            s = n > 1e-6f ? dot(u, r) / n : 0.0f;
        } else {
            s = u[0];
        }
        const float c = kSpeedOfSound / (l.distance > 0 ? l.distance : 1.0f);
        const float vl = dot(l.vel, u) * l.doppler, vs = dot(p.vel, u) * l.doppler;
        double k = double(c + vl) / double(c + vs);
        if (!(k > 0.25)) k = 0.25;
        if (k > 4.0) k = 4.0;
        rate *= k;
    }
    left *= gain * std::sqrt(std::fmin(1.0f, 1.0f - s));
    right *= gain * std::sqrt(std::fmin(1.0f, 1.0f + s));
}

void mix(float* out, int frames) {
    std::memset(out, 0, sizeof(float) * 2 * size_t(frames));
    if (!g_ds || g_ds->refs <= 0) return;
    for (Buffer* b : g_buffers) {
        if (!b->playing || !b->data || !b->block) continue;
        const u32 n = b->data->size / b->block;
        if (!n) continue;
        float left = db(b->volume), right = left;
        if (b->pan > 0) left *= db(-b->pan);
        if (b->pan < 0) right *= db(b->pan);
        double rate = double(b->freq ? b->freq : b->rate);
        spatialize(b, left, right, rate);
        if (!g_focused) left = right = 0;  // muted, its position still moving
        const double step = rate / double(g_rate);
        for (int i = 0; i < frames; ++i) {
            const u32 f0 = u32(b->pos);
            const float t = float(b->pos - double(f0));
            const u32 f1 = f0 + 1 < n ? f0 + 1 : (b->looping ? 0 : f0);
            for (unsigned ch = 0; ch < 2; ++ch) {
                const float v = sample(b, f0, ch) + (sample(b, f1, ch) - sample(b, f0, ch)) * t;
                out[2 * i + ch] += v * (ch ? right : left);
            }
            b->pos += step;
            if (b->pos >= double(n)) {
                if (b->looping) {
                    b->pos = std::fmod(b->pos, double(n));
                } else {
                    b->playing = false;
                    b->pos = 0;
                    break;
                }
            }
        }
    }
}

}  // namespace dsound
}  // namespace

void sound_open(int rate) {
    {
        std::lock_guard lock(dsound::g_mutex);
        dsound::g_rate = rate;
    }
    cd_output(rate);  // the CD music's output too (sys_cd.cpp)
}
// The effects (DirectSound), then the CD music added (sys_cd.cpp), clamped.
void sound_mix(float* out, int frames) {
    {
        std::lock_guard lock(dsound::g_mutex);
        if (dsound::g_rate) dsound::mix(out, frames);
        else std::memset(out, 0, sizeof(float) * 2 * size_t(frames));
    }
    cd_mix(out, frames);
    for (int i = 0; i < 2 * frames; ++i) out[i] = std::fmax(-1.0f, std::fmin(1.0f, out[i]));
}
void sound_focus(bool focused) {
    std::lock_guard lock(dsound::g_mutex);
    dsound::g_focused = focused;
}
int32_t ds_create(u32* out) {
    std::lock_guard lock(dsound::g_mutex);
    if (!dsound::g_rate) return dsound::kNoDriver;  // no output: "Sound - Off", as the original without a sound card
    if (!dsound::g_ds) dsound::g_ds = new dsound::DirectSound{dsound::word(const_cast<void**>(dsound::kDsVtable)), 0};
    dsound::g_ds->refs = 1;
    *out = dsound::word(dsound::g_ds);
    return dsound::kOk;
}

}  // namespace pux::pue1::game::sys
#endif
