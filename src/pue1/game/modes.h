// Small functions around the game modes, the drivers and the frontend's
// objects, ported from the assembly. Callees not ported yet: pending.def.
#pragma once

#include "cc/camera.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"
#include "game/fpu.h"
#include "game/messages.h"
#include "game/pending.h"
#include "game/sys.h"

namespace pux::pue1::game {

// Defined by other areas (src/game/game.h includes them all):
bool game_set_mode_0x41b7f0(Game* g, int32_t w, int32_t h);  // gamemodes.h


// 0x428e20: +0x50 = 0 (on the frontend object the game holds at +0x94).
inline void obj_0x428e20(void* o) { at<u32>(o, 0x50) = 0; }

// 0x408930: frees the list at +0x78 (each: 0x409930, then operator delete;
// the head is read again after each, the destructor unlinks it).
inline void obj_0x408930(void* o) {
    while (u8* p = ptr<u8>(o, 0x78)) {
        obj_0x409930(p);
        ::operator delete(p);
    }
}

// 0x4288e0: the game releases four frontend objects: +0x128c (0x43a180),
// +0x1290 (a GtTextureReference), +0x1294 (a GtImage), +0x1298 (0x408e20);
// each destroyed, freed, its slot cleared.
inline void game_0x4288e0(Game* g) {
    if (u8* p = ptr<u8>(g, 0x127c)) obj_0x43a180(p), ::operator delete(p);
    at<u32>(g, 0x127c) = 0;
    if (GtTextureReference* p = ptr<GtTextureReference>(g, 0x1280)) p->~GtTextureReference(), ::operator delete(p);
    at<u32>(g, 0x1280) = 0;
    if (GtImage* p = ptr<GtImage>(g, 0x1284)) p->GtImage::~GtImage(), ::operator delete(p);
    at<u32>(g, 0x1284) = 0;
    if (u8* p = ptr<u8>(g, 0x1288)) obj_0x408e20(p), ::operator delete(p);
    at<u32>(g, 0x1288) = 0;
}

// 0x4069d0: leaving a Thunder Race (mode 3): 0x42cb90 on +0x12c8, the camera
// +0x12ec reset, +0x1128 = 0, the display back to 640 x 480 (0x41b7f0), or
// the game quits.
inline void mode3_leave(Game* g) {
    obj_0x42cb90(ptr<u8>(g, 0x12bc));
    ptr<CcCamera>(g, 0x12dc)->Reset();
    at<u32>(g, 0x1128) = 0;
    if (!game_set_mode_0x41b7f0(g, 640, 480)) sys::post_quit(-1);
}

// 0x405390: leaving mode 4: as mode 3 (without +0x1128), then every driver
// deleted (the list +0x1230 unlinks itself), +0x161d = 1, +0x1288 = 0,
// +0x1110 (i64) = 0.
inline void mode4_leave(Game* g) {
    obj_0x42cb90(ptr<u8>(g, 0x12bc));
    ptr<CcCamera>(g, 0x12dc)->Reset();
    if (!game_set_mode_0x41b7f0(g, 640, 480)) sys::post_quit(-1);
    while (u8* d = ptr<u8>(g, 0x1228)) vcall<void*>(d, 0, 1);
    at<u8>(g, 0x160d) = 1;
    at<u32>(g, 0x1278) = 0;
    at<i64>(g, 0x1110) = 0;
}

// 0x42b720 (driver, float seconds): a driver's restart. Nothing if a restart
// is already counting down (+0x2c with +0x30 > 0) or done (+0x2d). Else the
// countdown starts: +0x2c = 1, +0x30 = seconds x 100,000 ticks (ftol). With
// 0 s (or NaN, in PUE1) the restart is immediate: message 7 (code 0x14, the driver's +0x34) to
// the driver's object +0x14, +0x2d = 1, and the countdown flag cleared.
template <class X>
inline void driver_restart(void* d, float seconds) {
    if (at<u8>(d, 0x2c) && at<int32_t>(d, 0x30) > 0) return;
    if (at<u8>(d, 0x2d)) return;
    const X ticks = X(seconds) * X(100000.0);  // 0x43c510
    at<u8>(d, 0x2c) = 1;
    at<int32_t>(d, 0x30) = static_cast<int32_t>(static_cast<i64>(ticks));  // _ftol: truncation
    // PUE1: fcomp; test ah, 0x40; je: equal or unordered goes on (PT-BR: jp, equal only).
    if (!(seconds == 0.0f || seconds != seconds)) return;  // 0x43c500
    u8 msg[0x14];
    msg_init(msg, 0, 7);
    at<u32>(msg, 0x0c) = 0x14;
    at<u8>(d, 0x2d) = 1;
    at<u32>(msg, 0x10) = at<u32>(d, 0x34);
    msg_send(msg, at<u32>(d, 0x14), 1);
    at<u8>(d, 0x2c) = 0;
}

}  // namespace pux::pue1::game
