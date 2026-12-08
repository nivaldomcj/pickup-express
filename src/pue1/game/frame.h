// 0x419630: the main game object's per-frame tick, ported from the assembly.
//
//   window inactive (+0x25 == 0): Sleep(50), nothing else
//   input devices +0x10b8, +0x10bc, +0x10b0, +0x10b4 polled (0x41d9e0)
//   the clock and scheduler (0x41c790; paused = byte +0x161c)
//   0x41e040 on +0x6c, +0x68, +0x70
//   paused: done. Otherwise the state machine:
//     state +0x294 (1, 2, 3), requested +0x284, sub-states +0x298 / +0x29c,
//     game mode +0x2a0 (1-4) with their requests +0x288, +0x28c, +0x290
//     (a requested mode 5 becomes 0).
//     On a request: leave the current state (1: by sub-state, the object
//     +0x94 released; 2: 0x41a760; 3: the mode's leave function, then
//     0x408930 on +0x12f0 for any mode), take the requests, enter the new
//     state (1: 0x4198e0, 2: 0x419c40, 3: 0x41a600).
//     Then the state's frame (1: 0x41a920, 2: 0x41b610, 3: the drivers'
//     restart timers, then the mode's frame function).
#pragma once

#include "game/clock.h"
#include "game/gamemodes.h"
#include "game/modes.h"
#include "game/states.h"
#include "game/pending.h"

namespace pux::pue1::game {

namespace frame {
constexpr unsigned kActive = 0x23, kPaused = 0x160c, kRequest = 0x284, kSubRequest = 0x288, kSub2Request = 0x28c, kModeRequest = 0x290,
                   kState = 0x294, kSub = 0x298, kSub2 = 0x29c, kMode = 0x2a0, kHeld = 0x98, kDrivers = 0x1228;
// The EDI the tick is called with (it keeps it): the main loop's, or the loading
// callback's this (game + 4, 0x41fea0). With ESI = the game it is what the clock's
// "DeltaTime" log line formats (clock::stray_edi; batch 6, 10.4.5).
inline u32 caller_edi = 0;
}

template <class X>
void frame_tick(Game* g) {
    using namespace frame;
    if (!at<u8>(g, kActive)) {
        sys::sleep(50);
        return;
    }
    net_poll(g, at<u32>(g, 0x10b8));
    net_poll(g, at<u32>(g, 0x10bc));
    net_poll(g, at<u32>(g, 0x10b0));
    net_poll(g, at<u32>(g, 0x10b4));
    clock::stray_edi = caller_edi;  // 0x41c790 is called with the tick's EDI and ESI = the game
    clock::stray_esi = pux::cc::ptr_bits(g);
    clock_tick<X>(g, at<u8>(g, kPaused) != 0);
    game_update_0x41e040(g, at<u32>(g, 0x6c));
    game_update_0x41e040(g, at<u32>(g, 0x68));
    game_update_0x41e040(g, at<u32>(g, 0x70));
    if (at<u8>(g, kPaused)) return;

    if (at<u32>(g, kRequest)) {
        switch (at<u32>(g, kState)) {
        case 1:
            switch (at<u32>(g, kSub)) {
            case 3:
                game_0x4288e0(g);
                at<u8>(ptr<u8>(g, kHeld), 0x44) = 0;
                obj_0x428e20(ptr<u8>(g, kHeld));
                break;
            case 2:
                at<u8>(ptr<u8>(g, kHeld), 0x44) = 0;
                obj_0x428e20(ptr<u8>(g, kHeld));
                break;
            case 1:
                at<u8>(ptr<u8>(g, kHeld), 0x44) = 0;
                break;
            default:
                goto take;
            }
            at<u32>(g, kHeld) = 0;
            break;
        case 2:
            state2_leave_0x41a760<X>(g);
            break;
        case 3:
            switch (at<u32>(g, kMode)) {
            case 1: mode1_leave_0x405b70<X>(g); break;
            case 2: mode2_leave_0x4075e0(g); break;
            case 3: mode3_leave(g); break;
            case 4: mode4_leave(g); break;
            default: break;
            }
            obj_0x408930(ptr<u8>(g, 0x12e0));
            break;
        default:
            break;
        }
    take:
        at<u32>(g, kState) = at<u32>(g, kRequest);
        at<u32>(g, kRequest) = 0;
        if (at<u32>(g, kSubRequest)) at<u32>(g, kSub) = at<u32>(g, kSubRequest), at<u32>(g, kSubRequest) = 0;
        if (at<u32>(g, kSub2Request)) at<u32>(g, kSub2) = at<u32>(g, kSub2Request), at<u32>(g, kSub2Request) = 0;
        if (at<u32>(g, kModeRequest)) {  // PUE1: any request taken (PT-BR turns a 5 into 0; 10.4.5)
            at<u32>(g, kMode) = at<u32>(g, kModeRequest);
            at<u32>(g, kModeRequest) = 0;
        }
        switch (at<u32>(g, kState)) {
        case 1: state1_enter_0x4198e0(g); break;
        case 2: state2_enter_0x419c40<X>(g); break;
        case 3: state3_enter_0x41a600<X>(g); break;
        default: break;
        }
    }

    switch (at<u32>(g, kState)) {
    case 1: state1_frame_0x41a920<X>(g); return;
    case 2: state2_frame_0x41b610<X>(g); return;
    case 3: break;
    default: return;
    }
    // Drivers with a restart timer running (+0x2c): lowered by the frame (+0x30,
    // the low word of the frame's ticks); below zero, restart (0x42b720(0.0)).
    for (u8* d = ptr<u8>(g, kDrivers); d; d = ptr<u8>(d, 0x4)) {
        if (!at<u8>(d, 0x2c)) continue;
        const u32 left = at<u32>(d, 0x30) - at<u32>(g, clock::kFrameTicks);  // sub; jns
        at<u32>(d, 0x30) = left;
        if (left >> 31) driver_restart<X>(d, 0.0f);
    }
    switch (at<u32>(g, kMode)) {
    case 1: mode1_frame_0x405c70<X>(g); break;
    case 2: mode2_frame_0x4076a0<X>(g); break;
    case 3: mode3_frame_0x406a20<X>(g); break;
    case 4: mode4_frame_0x405410<X>(g); break;
    default: break;
    }
}

}  // namespace pux::pue1::game
