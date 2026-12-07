// The game clock and task scheduler of Pickup.exe (FUN_0041cdd0 reset,
// FUN_0041ceb0 tick; docs/engine/engine-timing.md). Game time counts 10 µs ticks;
// fixed-step tasks (the physics bodies, 100 Hz) run on their own deadlines,
// independent of the frame rate, then the variable tasks run once per frame.
//
// The counter is whatever the caller passes (QueryPerformanceCounter in the
// original): a live clock, or a recording's values for a replay.
#pragma once

#include <cstdint>

namespace pux::engine {

class Scheduler;

// A task (the original's base at 0x42cd90, vftable 0x43db30). Field comments
// give the original's offsets.
class Task {
public:
    virtual ~Task() = default;
    virtual void update() = 0;  // vftable slot 2

    bool fixed = false;        // +0x1c type: 1 = fixed step
    bool remove = false;       // +0x20 deleted after its update
    int64_t period = 100000;   // +0x28 in ticks (1 s)
    int64_t start = 0;         // +0x30 game time at creation
    int64_t next = 0;          // +0x38 the last run (fixed: advanced by the period)
    int64_t last_delta = 0;    // +0x40
    float since_start = 0;     // +0x48 seconds
    float game_time = 0;       // +0x4c
    float delta = 0;           // +0x50

private:
    friend class Scheduler;
    Task* link = nullptr;  // +0x14 next in the list
};

class Scheduler {
public:
    // FUN_0041cdd0: game time zero at `counter`, `frequency` counts per second.
    void reset(int64_t counter, int64_t frequency);

    // FUN_0041ceb0: one frame at `counter`. Paused: game time stops. Otherwise
    // game time advances (a frame over 1 s advances by the previous frame's
    // length instead), every due fixed-step task runs until it has caught up
    // (the least overdue first), then the variable tasks run once.
    void tick(int64_t counter, bool paused);

    // At the head of the list; starts now (start = next = game time).
    void add(Task* t);
    // A physics body (FUN_004111c0): fixed, 10 ms, its first deadline (next,
    // +0x38) aligned down to a 10 ms boundary; its start is not.
    void add_body(Task* t);

    int64_t time() const { return time_; }             // +0x10e0 ticks
    int64_t frame_ticks() const { return frame_ticks_; }  // +0x10e8
    float seconds() const { return seconds_; }         // +0x10f0
    float frame_delta() const { return frame_delta_; }  // +0x10f4
    int overruns() const { return overruns_; }          // frames over 1 s

private:
    void run(Task* t);  // the floats, update, removal (fixed: next advanced first)

    Task* head_ = nullptr;     // +0x122c
    int64_t frequency_ = 1;    // +0x10c0
    int64_t zero_ = 0;         // +0x10c8 counter at game time zero
    int64_t last_ = 0;         // +0x10d0
    int64_t frame_counts_ = 0;  // +0x10d8
    int64_t time_ = 0;
    int64_t frame_ticks_ = 0;
    float seconds_ = 0, frame_delta_ = 0;
    int overruns_ = 0;
};

// x87 conversions at 24-bit precision (the game's, under gtDirect3D): the
// exact value rounded once to float. ticks × 1e-5 (the constant a double),
// and a / b of two integers.
float ticks_to_seconds(int64_t ticks);
float ratio(int64_t a, int64_t b);

}  // namespace pux::engine
