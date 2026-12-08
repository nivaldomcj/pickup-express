// The platform layer's game-facing functions, natively (src/game/platform_stubs.h:
// what each does in the original and what replaces it). In the substitution
// build these names are the original's (pending.cpp, platform.def).
#include "game/platform_stubs.h"

#include "game/game.h"
#include "game/input.h"

#include "cc/ccmath.h"

#ifndef PUX_SUBST
namespace pux::pue1::game {

// ---- input: none here (input.cpp) ----

// ---- network: ported (src/game/net*.h; the native entry points in net.cpp) ----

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
// 0x43a150: constructor (then AVIFileInit: none natively).
void* fn_0x43a150(void* a) {
    at<u32>(a, 0x0) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x8) = 0;
    at<u8>(a, 0xc) = 1;
    at<u32>(a, 0x10) = 0xffffffffu;
    at<u32>(a, 0x14) = 0;
    at<u32>(a, 0x18) = 0;
    return a;
}
// 0x43a180: closed (the frame decoder, stream and file released: never had
// natively), reset (then AVIFileExit: none natively).
void obj_0x43a180(void* a) {
    at<u32>(a, 0x8) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x0) = 0;
    platform_detail::avi_reset(a);
}
// 0x43a1d0 (path): closed and reset as 0x43a180, then AVIFileOpenA, which
// fails natively: false.
bool fn_0x43a1d0(void* a, const char*) {
    obj_0x43a180(a);
    return false;
}
// 0x43a2d0 (seconds, image): without a stream (+0x04) +0x0c = 1 and false.
bool fn_0x43a2d0(void* a, float, void*) {
    at<u8>(a, 0xc) = 1;
    return false;
}

}  // namespace pux::pue1::game
#endif
