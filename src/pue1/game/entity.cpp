// The native vtables of the game object bases and the players (entity.h,
// player.h): our functions in the original's slot order. In the substitution
// build the objects keep the original's vtables.
#include "game/game.h"
#include "game/player.h"

#ifndef PUX_SUBST
#include <cstdio>
#include <cstdlib>

namespace pux::pue1::game {
namespace {
// _purecall (0x43c9b0): a pure virtual slot.
[[noreturn]] void PUX_THISCALL purecall(void*) {
    std::fprintf(stderr, "pure virtual call (Pickup.exe 0x43c9b0)\n");
    std::abort();
}
template <class F>
void* fp(F f) {
    return ::pux::pue1::game::slot(f);  // checked: thiscall in the 32-bit builds
}
}  // namespace

namespace vt {
void* const kEntity[2] = {fp(&entity_vdelete), fp(&purecall)};
void* const kTask[3] = {fp(&task_vdelete), fp(&purecall), fp(&purecall)};
void* const kBody[20] = {
    fp(&body_vdelete),          // 0  0x411440
    fp(&purecall),              // 1
    fp(&purecall),              // 2  update
    fp(&nop_0x411300),          // 3
    fp(&nop_0x411300),          // 4
    fp(&body_place),            // 5  0x411500
    fp(&body_position),         // 6  0x411310
    fp(&body_position_ref),     // 7  0x42ba40
    fp(&body_rotation),         // 8  0x411340
    fp(&body_obb_copy),         // 9  0x411360
    fp(&body_sphere<pux::cc::Real>),    // 10 0x411560
    fp(&body_velocity),         // 11 0x411400
    fp(&body_mass),             // 12 0x411430
    fp(&ret0_0x42bee0),         // 13
    fp(&ret0_0x42bee0),         // 14
    fp(&ret0_0x42bee0),         // 15
    fp(&body_contact<pux::cc::Real>),   // 16 0x4116c0
    fp(&nop_0x4116b0),          // 17
    fp(&body_move<pux::cc::Real>),      // 18 0x411640
    fp(&nop_0x4116a0),          // 19
};
void* const kPlayer[3] = {fp(&player_vdelete), fp(&ret0_0x42bee0), fp(&ret0_0x42bee0)};
void* const kHuman[3] = {fp(&human_vdelete), fp(&ret0_0x42bee0), fp(&ret_this_0x40a680)};
}  // namespace vt
}  // namespace pux::pue1::game
#endif
