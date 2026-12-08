// The game clock and the task scheduler: 0x41c6b0 (reset) and 0x41c790 (tick),
// methods of the main game object, ported from the assembly
// (docs/engine/engine-timing.md). Game time counts 10 µs ticks.
//
// Game fields (i64 unless noted):
//   +0x10c0 counter frequency   +0x10c8 counter at game time zero
//   +0x10d0 counter at the last tick   +0x10d8 last frame, in counts
//   +0x10e0 game time (ticks)   +0x10e8 last frame (ticks)
//   +0x10f0, +0x10f4 (float) game time, last frame, in seconds
//   +0x1108 a countdown, lowered by each frame, never below 0
//   +0x1118 frame time accumulated (the first 5 s feed +0x78 to the car)
//   +0x78   (float) an analog steering value decaying at 5/s; for the first
//           5 s it is the player's car's analog steering (0x432850)
//   +0x12dc the player (its +0x44: the car)
#pragma once

#include "game/exe.h"
#include "game/fpu.h"
#include "game/objects.h"
#include "game/sys.h"

#ifndef PUX_SUBST
#include "vehicle/controls.h"
#endif

namespace pux::pue1::game {

namespace clock {
constexpr unsigned kFrequency = 0x10c0, kZero = 0x10c8, kLast = 0x10d0, kFrameCounts = 0x10d8, kTime = 0x10e0, kFrameTicks = 0x10e8,
                   kSeconds = 0x10f0, kFrameSeconds = 0x10f4, kCountdown = 0x1108, kWarmup = 0x1118, kSteer = 0x7c, kPlayer = 0x12d0;
constexpr i64 kTicksPerSecond = 100000;
// The "DeltaTime = 0, DeltaCounter = %I64d" line: the original pushes no value, so
// its log formats the 8 bytes above its two arguments, the tick's saved EDI and ESI
// (its caller's registers). The substitution build's entry thunk keeps them here
// (src/pxgame/subst-pue1/core.inc): the line's length is a heap block's size, and a
// replay's heap must match the recording's. Natively 0.
inline u32 stray_edi = 0, stray_esi = 0;
}  // namespace clock

namespace detail {
// _allmul: the 64-bit product, wrapping.
inline i64 mul64(i64 a, i64 b) { return static_cast<i64>(static_cast<uint64_t>(a) * static_cast<uint64_t>(b)); }
// counts * 100000 / frequency (_allmul, _alldiv: truncation toward zero).
inline i64 to_ticks(i64 counts, i64 frequency) { return mul64(counts, clock::kTicksPerSecond) / frequency; }

// The task's floats from its run time and the delta (fild; fmul 1e-5; fstp).
template <class X>
inline void task_times(void* t, i64 delta) {
    const i64 next = at<i64>(t, task::kNextRun);
    at<float>(t, task::kSinceStart) = ticks_to_seconds<X>(next - at<i64>(t, task::kStart));
    at<float>(t, task::kGameTime) = ticks_to_seconds<X>(next);
    at<float>(t, task::kDelta) = ticks_to_seconds<X>(delta);
}

inline void analog_steer(void* car, float v) {
#ifdef PUX_SUBST
    orig<void(PUX_THISCALL*)(void*, float)>(0x432850)(car, v);
#else
    pux::pue1::vehicle::set_analog_steer(*static_cast<pux::pue1::vehicle::Car*>(car), v);
#endif
}
}  // namespace detail

// 0x41c6b0: game time zero now; every task's times cleared.
inline void clock_reset(Game* g) {
    using namespace clock;
    sys::qpc(&at<i64>(g, kZero));
    sys::qpf(&at<i64>(g, kFrequency));
    at<i64>(g, kLast) = at<i64>(g, kZero);
    at<i64>(g, kFrameCounts) = 0;
    at<i64>(g, kTime) = 0;
    at<i64>(g, kFrameTicks) = 0;
    at<u32>(g, kSeconds) = 0;
    at<u32>(g, kFrameSeconds) = 0;
    for (u8* t = ptr<u8>(g, game::kTasks); t; t = ptr<u8>(t, task::kNext))
        for (unsigned off = task::kNextRun; off <= task::kDelta; off += 4) at<u32>(t, off) = 0;
    for (unsigned off = 0x1618; off <= 0x1630; off += 8) at<i64>(g, off) = -100000;
    at<i64>(g, 0x1100) = 0;
    at<i64>(g, 0x10f8) = 0;
}

// 0x41c790: one frame. Paused: game time stops (the zero follows the counter).
// Otherwise game time advances (a frame over 1 s advances by the previous
// frame's length instead), the due fixed-step tasks run (the least overdue
// first; one more than 5 s behind skips whole periods), then the variable
// tasks once.
template <class X>
void clock_tick(Game* g, bool paused) {
    using namespace clock;
    i64 now;
    sys::qpc(&now);
    if (paused) {
        const i64 d = now - at<i64>(g, kLast);
        at<i64>(g, kLast) = now;
        at<i64>(g, kZero) += d;
        return;
    }
    const i64 d = now - at<i64>(g, kLast);
    if (detail::to_ticks(d, at<i64>(g, kFrequency)) > kTicksPerSecond) {
        at<i64>(g, kZero) += d - at<i64>(g, kFrameCounts);
        at<i64>(g, kLast) = now;
        sys::log(g, exe::str(0x441b7c));  // "More then 1 second, overrun, ..."
    } else {
        at<i64>(g, kFrameCounts) = d;
        at<i64>(g, kLast) = now;
    }
    const i64 freq = at<i64>(g, kFrequency);
    at<i64>(g, kTime) = detail::to_ticks(at<i64>(g, kLast) - at<i64>(g, kZero), freq);
    const i64 frame = detail::to_ticks(at<i64>(g, kFrameCounts), freq);
    at<i64>(g, kFrameTicks) = frame;
    if (frame == 0) sys::log(g, exe::str(0x441b58), i64((u64(clock::stray_esi) << 32) | clock::stray_edi));  // "DeltaTime = 0, ..."; the original passes no value

    at<float>(g, kSeconds) = F(ratio<X>(at<i64>(g, kLast) - at<i64>(g, kZero), freq));
    at<i64>(g, kCountdown) -= frame;
    const X q = ratio<X>(at<i64>(g, kFrameCounts), freq);
    at<float>(g, kFrameSeconds) = F(q);
    float& steer = at<float>(g, kSteer);
    if (q > X(1))
        at<u32>(g, kSteer) = 0;
    else
        steer = F(X(steer) - (q * X(steer)) * X(5));
    if (steer > -0.01f && steer < 0.01f) at<u32>(g, kSteer) = 0;  // 0x43c970, 0x43c504
    i64& warm = at<i64>(g, kWarmup);
    if (warm < 500000) {
        warm += frame;
        if (warm >= 500000) at<u32>(g, kSteer) = 0;
        if (u8* player = ptr<u8>(g, kPlayer))
            if (u8* car = ptr<u8>(player, 0x44)) detail::analog_steer(car, steer);
    } else {
        warm += frame;
    }
    if (at<i64>(g, kCountdown) < 0) at<i64>(g, kCountdown) = 0;

    // Fixed-step tasks (type != 0), the least overdue first, each until it has
    // caught up. Game time is read afresh at every use, as the original does.
    auto time = [g] { return at<i64>(g, kTime); };
    for (;;) {
        u8* best = nullptr;
        for (u8* t = ptr<u8>(g, game::kTasks); t; t = ptr<u8>(t, task::kNext)) {
            if (at<u32>(t, task::kType) == 0) continue;
            const i64 late = time() - at<i64>(t, task::kNextRun);
            if (late < at<i64>(t, task::kPeriod)) continue;
            if (!best || late < time() - at<i64>(best, task::kNextRun)) best = t;
        }
        if (!best) break;
        const i64 late = time() - at<i64>(best, task::kNextRun);
        if (late > 500000) {  // more than 5 s behind: skip whole periods, no update
            const i64 period = at<i64>(best, task::kPeriod);
            at<i64>(best, task::kNextRun) += detail::mul64(late / period, period);
            at<i64>(best, task::kLastDelta) = 0;
            detail::task_times<X>(best, period);
            continue;
        }
        i64 period = at<i64>(best, task::kPeriod);
        i64 next = at<i64>(best, task::kNextRun) + period;
        if (next > time()) continue;
        for (;;) {
            at<i64>(best, task::kNextRun) = next;
            at<i64>(best, task::kLastDelta) = period;
            detail::task_times<X>(best, period);
            vcall(best, task::kSlotUpdate);
            if (at<u8>(best, task::kRemove)) {
                vcall<void*>(best, task::kSlotDelete, 1);
                break;
            }
            period = at<i64>(best, task::kPeriod);
            next = at<i64>(best, task::kNextRun) + period;
            if (next > time()) break;
        }
    }

    // Variable tasks (type != 1): once, with the time since their last run.
    for (u8* t = ptr<u8>(g, game::kTasks); t;) {
        u8* following = ptr<u8>(t, task::kNext);
        if (at<u32>(t, task::kType) != 1) {
            const i64 since = time() - at<i64>(t, task::kNextRun);
            if (since > 0) {
                at<i64>(t, task::kLastDelta) = since;
                at<i64>(t, task::kNextRun) = time();
                detail::task_times<X>(t, since);
                vcall(t, task::kSlotUpdate);
                if (at<u8>(t, task::kRemove)) vcall<void*>(t, task::kSlotDelete, 1);
            }
        }
        t = following;
    }
}

}  // namespace pux::pue1::game
