// pux-game-clock-check-pue1 (tests/game_clock_check.cpp for PUE1's tree, src/pue1, 10.4.6):
// the game clock and scheduler ported on the original's
// layout (src/game/clock.h, float instance, native vtables, objects in the
// arena) against the engine's earlier port (src/engine/scheduler.h) on the
// same frames: two fixed-step tasks (10 ms and 33 ms) and a variable one, an
// uneven frame sequence with a pause, a frame over 1 s and one over 5 s.
// Every task's runs and floats must agree. (The ported code itself is checked
// against the original inside the game: docs/port/game-port.md, "Substitution".)
//
//   pux-game-clock-check <game folder>
//
// The folder (the disc tree or an installed copy) gives its Pickup.exe, read
// for the strings the clock logs (exe::load), as pux-game reads it.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "engine/scheduler.h"
#include "game/clock.h"
#include "game/exe.h"

using namespace pux::pue1::game;

namespace {

std::vector<std::string> g_ours, g_theirs;
i64 g_counter;
void fake_qpc(i64* v) { *v = g_counter; }
void fake_qpf(i64* v) { *v = 3579545; }  // the XP VM's ACPI timer

void PUX_THISCALL task_update(void* t) {
    char line[160];
    std::snprintf(line, sizeof line, "task %u: next %lld delta %lld floats %a %a %a", at<u32>(t, 0x0c), (long long)at<i64>(t, task::kNextRun),
                  (long long)at<i64>(t, task::kLastDelta), double(at<float>(t, task::kSinceStart)), double(at<float>(t, task::kGameTime)),
                  double(at<float>(t, task::kDelta)));
    g_ours.push_back(line);
}
void* PUX_THISCALL task_delete(void* t, int) { return t; }
void* const kVtable[] = {reinterpret_cast<void*>(&task_delete), nullptr, reinterpret_cast<void*>(&task_update)};

struct EngineTask : pux::engine::Task {
    unsigned id = 0;
    void update() override {
        char line[160];
        std::snprintf(line, sizeof line, "task %u: next %lld delta %lld floats %a %a %a", id, (long long)next, (long long)last_delta,
                      double(since_start), double(game_time), double(delta));
        g_theirs.push_back(line);
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return std::fprintf(stderr, "usage: %s <game folder>\n", argv[0]), 2;
    std::string exe_path = std::string(argv[1]) + "/PickUp.exe";  // PUE1's name (also Pickup.exe)
    if (!exe::load(exe_path.c_str())) exe_path = std::string(argv[1]) + "/Pickup.exe";
    if (!exe::load(exe_path.c_str()))
        return std::fprintf(stderr, "%s: missing, or not PUE1's PickUp.exe\n", exe_path.c_str()), 2;
    sys::qpc_hook = fake_qpc;
    sys::qpf_hook = fake_qpf;
    u8* g = new u8[0x1700]();
    // Tasks as the constructors 0x42cd90 + 0x432580 leave them, then added at the head.
    const i64 periods[3] = {1000, 3300, 0};
    const u32 types[3] = {1, 1, 0};
    EngineTask et[3];
    pux::engine::Scheduler sched;
    g_counter = 1000000;
    clock_reset(reinterpret_cast<Game*>(g));
    sched.reset(g_counter, 3579545);
    for (unsigned k = 0; k < 3; ++k) {
        u8* t = new u8[0x60]();
        set_vtable(t, kVtable);
        at<u32>(t, 0x0c) = k;
        at<u32>(t, task::kType) = types[k];
        at<i64>(t, task::kPeriod) = types[k] ? periods[k] : 100000;
        set_ptr(t, task::kNext, ptr<u8>(g, game::kTasks));
        set_ptr(g, game::kTasks, t);
        et[k].id = k;
        et[k].fixed = types[k] == 1;
        et[k].period = types[k] ? periods[k] : 100000;
        sched.add(&et[k]);
    }
    // Frames in counter units: ~60 Hz with jitter, a pause, an overrun (1.5 s), a stall (7 s).
    const i64 steps[] = {59659, 60000, 59000, 61234, 0, 59659, 5368, 120000, 5369317, 59659, 25055815, 59659, 59659, 1, 59659};
    for (size_t f = 0; f < sizeof steps / sizeof steps[0]; ++f) {
        const bool paused = f == 6;
        g_counter += steps[f];
        clock_tick<float>(reinterpret_cast<Game*>(g), paused);
        sched.tick(g_counter, paused);
        char a[120], b[120];
        std::snprintf(a, sizeof a, "frame %zu: time %lld %a %a", f, (long long)at<i64>(g, clock::kTime), double(at<float>(g, clock::kSeconds)),
                      double(at<float>(g, clock::kFrameSeconds)));
        std::snprintf(b, sizeof b, "frame %zu: time %lld %a %a", f, (long long)sched.time(), double(sched.seconds()), double(sched.frame_delta()));
        g_ours.push_back(a), g_theirs.push_back(b);
    }
    size_t same = 0, n = std::max(g_ours.size(), g_theirs.size());
    for (size_t i = 0; i < n; ++i) {
        const std::string& x = i < g_ours.size() ? g_ours[i] : "-";
        const std::string& y = i < g_theirs.size() ? g_theirs[i] : "-";
        if (x == y) ++same;
        else if (n - same < 30) std::printf("  ours   %s\n  engine %s\n", x.c_str(), y.c_str());
    }
    std::printf("%zu of %zu lines agree (%zu task runs)\n", same, n, g_ours.size());
    std::printf(same == n ? "ok\n" : "FAILED\n");
    return same == n ? 0 : 1;
}
