// 0x419130: the main game object's per-frame tick, ported from the assembly.
//
//   window inactive (+0x25 == 0): Sleep(50), nothing else
//   input devices +0x10b8, +0x10bc, +0x10b0, +0x10b4 polled (0x41d600)
//   the clock and scheduler (0x41c480; paused = byte +0x161c)
//   0x41dc50 on +0x6c, +0x68, +0x70
//   paused: done. Otherwise the state machine:
//     state +0x294 (1, 2, 3), requested +0x284, sub-states +0x298 / +0x29c,
//     game mode +0x2a0 (1-4) with their requests +0x288, +0x28c, +0x290
//     (a requested mode 5 becomes 0).
//     On a request: leave the current state (1: by sub-state, the object
//     +0x94 released; 2: 0x41a320; 3: the mode's leave function, then
//     0x4088a0 on +0x12f0 for any mode), take the requests, enter the new
//     state (1: 0x4193e0, 2: 0x419730, 3: 0x41a1c0).
//     Then the state's frame (1: 0x41a540, 2: 0x41b2c0, 3: the drivers'
//     restart timers, then the mode's frame function).
#pragma once

#include "game/clock.h"
#include "game/gamemodes.h"
#include "game/modes.h"
#include "game/states.h"
#include "game/pending.h"

namespace pux::pue2::game {

namespace frame {
constexpr unsigned kActive = 0x25, kPaused = 0x1600, kRequest = 0x278, kSubRequest = 0x27c, kSub2Request = 0x280, kModeRequest = 0x284,
                   kState = 0x288, kSub = 0x28c, kSub2 = 0x290, kMode = 0x294, kHeld = 0x88, kDrivers = 0x1224;
}

template <class X>
void frame_tick(Game* g) {
    using namespace frame;
    if (!at<u8>(g, kActive)) {
        sys::sleep(50);
        return;
    }
    net_poll(g, at<u32>(g, 0x10ac));
    net_poll(g, at<u32>(g, 0x10b0));
    net_poll(g, at<u32>(g, 0x10a4));
    net_poll(g, at<u32>(g, 0x10a8));
    clock_tick<X>(g, at<u8>(g, kPaused) != 0);
    game_update_0x41dc50(g, at<u32>(g, 0x60));
    game_update_0x41dc50(g, at<u32>(g, 0x5c));
    game_update_0x41dc50(g, at<u32>(g, 0x64));
    if (at<u8>(g, kPaused)) return;

    if (at<u32>(g, kRequest)) {
        switch (at<u32>(g, kState)) {
        case 1:
            switch (at<u32>(g, kSub)) {
            case 3:
                game_0x4286b0(g);
                at<u8>(ptr<u8>(g, kHeld), 0x44) = 0;
                obj_0x428c00(ptr<u8>(g, kHeld));
                break;
            case 2:
                at<u8>(ptr<u8>(g, kHeld), 0x44) = 0;
                obj_0x428c00(ptr<u8>(g, kHeld));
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
            state2_leave_0x41a320<X>(g);
            break;
        case 3:
            switch (at<u32>(g, kMode)) {
            case 1: mode1_leave_0x405ac0<X>(g); break;
            case 2: mode2_leave_0x407550(g); break;
            case 3: mode3_leave(g); break;
            case 4: mode4_leave(g); break;
            default: break;
            }
            obj_0x4088a0(ptr<u8>(g, 0x12d4));
            break;
        default:
            break;
        }
    take:
        at<u32>(g, kState) = at<u32>(g, kRequest);
        at<u32>(g, kRequest) = 0;
        if (at<u32>(g, kSubRequest)) at<u32>(g, kSub) = at<u32>(g, kSubRequest), at<u32>(g, kSubRequest) = 0;
        if (at<u32>(g, kSub2Request)) at<u32>(g, kSub2) = at<u32>(g, kSub2Request), at<u32>(g, kSub2Request) = 0;
        if (at<u32>(g, kModeRequest)) {
            if (at<u32>(g, kModeRequest) == 5) at<u32>(g, kModeRequest) = 0;
            at<u32>(g, kMode) = at<u32>(g, kModeRequest);
            at<u32>(g, kModeRequest) = 0;
        }
        switch (at<u32>(g, kState)) {
        case 1: state1_enter_0x4193e0(g); break;
        case 2: state2_enter_0x419730<X>(g); break;
        case 3: state3_enter_0x41a1c0<X>(g); break;
        default: break;
        }
    }

    switch (at<u32>(g, kState)) {
    case 1: state1_frame_0x41a540<X>(g); return;
    case 2: state2_frame_0x41b2c0<X>(g); return;
    case 3: break;
    default: return;
    }
    // Drivers with a restart timer running (+0x2c): lowered by the frame (+0x30,
    // the low word of the frame's ticks); below zero, restart (0x42b4d0(0.0)).
    for (u8* d = ptr<u8>(g, kDrivers); d; d = ptr<u8>(d, 0x4)) {
        if (!at<u8>(d, 0x2c)) continue;
        const u32 left = at<u32>(d, 0x30) - at<u32>(g, clock::kFrameTicks);  // sub; jns
        at<u32>(d, 0x30) = left;
        if (left >> 31) driver_restart<X>(d, 0.0f);
    }
    switch (at<u32>(g, kMode)) {
    case 1: mode1_frame_0x405bd0<X>(g); break;
    case 2: mode2_frame_0x407610<X>(g); break;
    case 3: mode3_frame_0x406960<X>(g); break;
    case 4: mode4_frame_0x405370<X>(g); break;
    default: break;
    }
}

}  // namespace pux::pue2::game
