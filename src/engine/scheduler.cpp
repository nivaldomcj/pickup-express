// The game clock and task scheduler of Pickup.exe (FUN_0041cdd0, FUN_0041ceb0;
// docs/engine/engine-timing.md, "Game clock and scheduler").
#include "engine/scheduler.h"

#include <cmath>

namespace pux::engine {

namespace {

// The float nearest to the exact value p + e (p a double, e its exact residual,
// |e| at most half an ulp of p), as an x87 at 24-bit precision rounds it: the
// double p rounds to the same float unless p is exactly halfway between two
// floats, where e decides.
float round_once(double p, double e) {
    const float f = static_cast<float>(p);
    if (static_cast<double>(f) == p || e == 0) return f;
    const float lo = static_cast<double>(f) < p ? f : std::nextafter(f, -INFINITY);
    const float hi = static_cast<double>(f) < p ? std::nextafter(f, INFINITY) : f;
    if (p != (static_cast<double>(lo) + static_cast<double>(hi)) * 0.5) return f;
    return e > 0 ? hi : lo;
}

constexpr double kTick = 1e-05;  // 0x43d548
constexpr int64_t kTicksPerSecond = 100000;

}  // namespace

float ticks_to_seconds(int64_t ticks) {
    const double x = static_cast<double>(ticks);  // exact below 2^53 (fild)
    const double p = x * kTick;
    return round_once(p, std::fma(x, kTick, -p));
}

float ratio(int64_t a, int64_t b) {
    const double x = static_cast<double>(a), y = static_cast<double>(b);
    const double q = x / y;
    const double r = std::fma(-q, y, x);  // x - q y, exact
    return round_once(q, (r > 0) == (y > 0) ? (r == 0 ? 0 : 1) : -1);
}

void Scheduler::reset(int64_t counter, int64_t frequency) {
    frequency_ = frequency;
    zero_ = last_ = counter;
    frame_counts_ = 0;
    time_ = frame_ticks_ = 0;
    seconds_ = frame_delta_ = 0;
}

void Scheduler::add(Task* t) {
    t->start = t->next = time_;
    t->link = head_;
    head_ = t;
}

void Scheduler::add_body(Task* t) {
    t->fixed = true;
    t->period = 1000;
    add(t);
    t->next = time_ - time_ % 1000;  // +0x38 only; the start stays
}

void Scheduler::run(Task* t) {
    t->since_start = ticks_to_seconds(t->next - t->start);
    t->game_time = ticks_to_seconds(t->next);
    t->delta = ticks_to_seconds(t->last_delta);
    t->update();
}

void Scheduler::tick(int64_t counter, bool paused) {
    if (paused) {  // the start moves with the counter: game time stands still
        zero_ += counter - last_;
        last_ = counter;
        return;
    }
    const int64_t elapsed = counter - last_;
    if (elapsed * kTicksPerSecond / frequency_ <= kTicksPerSecond) {
        frame_counts_ = elapsed;
    } else {
        zero_ += elapsed - frame_counts_;  // "More then 1 second overrun": the last frame's length counts
        ++overruns_;
    }
    last_ = counter;
    time_ = (last_ - zero_) * kTicksPerSecond / frequency_;
    frame_ticks_ = frame_counts_ * kTicksPerSecond / frequency_;
    seconds_ = ratio(last_ - zero_, frequency_);
    frame_delta_ = ratio(frame_counts_, frequency_);

    for (;;) {
        // The due fixed-step task the least overdue (the first in the list on a tie).
        Task* due = nullptr;
        for (Task* t = head_; t; t = t->link)
            if (t->fixed && time_ - t->next >= t->period && (!due || time_ - t->next < time_ - due->next)) due = t;
        if (!due) break;
        const int64_t behind = time_ - due->next;
        if (behind > 500000) {  // over 5 s behind: skip whole periods without running
            due->next += behind / due->period * due->period;
            due->last_delta = 0;
            due->since_start = ticks_to_seconds(due->next - due->start);
            due->game_time = ticks_to_seconds(due->next);
            due->delta = ticks_to_seconds(due->period);
            continue;
        }
        // Run it until it has caught up.
        while (time_ >= due->next + due->period) {
            due->next += due->period;
            due->last_delta = due->period;
            run(due);
            if (due->remove) {
                Task** l = &head_;
                while (*l != due) l = &(*l)->link;
                *l = due->link;
                delete due;
                break;
            }
        }
    }

    // The variable tasks, once, in list order.
    for (Task *t = head_, *next = nullptr; t; t = next) {
        next = t->link;
        if (t->fixed || time_ - t->next <= 0) continue;
        t->last_delta = time_ - t->next;
        t->next = time_;
        run(t);
        if (t->remove) {
            Task** l = &head_;
            while (*l != t) l = &(*l)->link;
            *l = t->link;
            delete t;
        }
    }
}

}  // namespace pux::engine
