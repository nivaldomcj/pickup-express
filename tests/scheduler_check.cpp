// pux-scheduler-check: src/engine/scheduler.cpp on synthetic clocks (no disc).
//  - 100 Hz bodies run once per 10 ms of game time whatever the frame lengths;
//  - a frame over 1 s advances game time by the previous frame's length;
//  - two due bodies: the least overdue runs first, each until caught up;
//  - ticks x 1e-5 and a / b rounded once to float, as the x87 at 24-bit
//    precision does, checked against exact integer arithmetic.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "engine/scheduler.h"

using pux::engine::Scheduler;
using pux::engine::Task;

namespace {

int g_bad = 0;
void expect(bool ok, const char* what) {
    std::printf("  %-64s %s\n", what, ok ? "ok" : "FAILED");
    g_bad += !ok;
}

struct Body : Task {
    std::string* log;
    char name;
    int runs = 0;
    void update() override {
        ++runs;
        if (log) *log += name;
    }
};

// The float nearest to n * 2^e (n > 0 an exact integer below 2^127),
// ties to even: the reference for the conversions.
float nearest(unsigned __int128 n, int e) {
    int bits = 0;
    for (unsigned __int128 v = n; v; v >>= 1) ++bits;
    const int drop = bits > 24 ? bits - 24 : 0;
    unsigned __int128 m = n >> drop;
    const unsigned __int128 rest = n - (m << drop), half = drop ? (unsigned __int128)1 << (drop - 1) : 0;
    if (drop && (rest > half || (rest == half && (m & 1)))) ++m;
    return std::ldexp(float(uint64_t(m)), e + drop);
}

}  // namespace

int main() {
    std::printf("scheduler:\n");
    {
        Scheduler s;
        const int64_t f = 3579545;  // a QPC frequency of the era
        s.reset(1000, f);
        Body b;
        b.log = nullptr;
        s.add_body(&b);
        int64_t c = 1000;
        const int64_t frames[] = {7000, 120000, 3000, 45000, 900, 61000, 250000, 17};
        for (int i = 0; i < 400; ++i) {
            c += frames[i % 8];
            s.tick(c, false);
        }
        expect(b.runs == s.time() / 1000, "one body step per 10 ms of game time");
        expect(b.delta == pux::engine::ticks_to_seconds(1000) && s.overruns() == 0, "body delta 0.01 s, no overrun");
    }
    {
        Scheduler s;
        s.reset(0, 100000);  // counts = ticks
        s.tick(50000, false);
        s.tick(50000 + 300000, false);  // 3 s: only the previous 0.5 s counts
        expect(s.time() == 100000 && s.overruns() == 1, "a frame over 1 s adds the previous frame's length");
        s.tick(400000, true);  // paused: game time stands
        s.tick(410000, false);
        expect(s.time() == 110000, "paused frames do not advance game time");
    }
    {
        Scheduler s;
        s.reset(0, 100000);
        std::string log;
        Body a, b;
        a.log = b.log = &log, a.name = 'a', b.name = 'b';
        s.add_body(&a);    // next 0
        s.tick(500, false);
        s.add_body(&b);    // next aligned down to 0 too; at the head
        s.tick(3500, false);
        expect(log == "bbbaaa", "equal lateness: the head first, each until caught up");
        log.clear();
        a.next -= 1000;  // a last ran at 2000, b at 3000
        s.tick(5500, false);  // b due at 4000 and 5000, a at 3000, 4000 and 5000
        expect(log == "bbaaa", "the least overdue first, each until caught up");
    }
    std::printf("x87 pc24 conversions:\n");
    {
        // 1e-5 as a double: m * 2^-69 exactly.
        const double c = 1e-05;
        int ce;
        const double cm = std::frexp(c, &ce);
        const uint64_t m = uint64_t(std::ldexp(cm, 53));
        bool ok = true;
        for (int64_t t = 1; t < 3000000 && ok; t += (t < 100000 ? 1 : 997)) ok = pux::engine::ticks_to_seconds(t) == nearest((unsigned __int128)t * m, ce - 53);
        expect(ok, "ticks x 1e-5 rounded once (3 million ticks)");
        ok = true;
        for (int64_t a = 1; a < 200000 && ok; a += 7)
            for (int64_t b : {int64_t(3579545), int64_t(1193182), int64_t(100000), int64_t(1000003)}) {
                // a / b = (a * 2^k / b) * 2^-k, the remainder deciding ties and rounding.
                const int k = 100;
                const unsigned __int128 num = (unsigned __int128)a << k;
                unsigned __int128 q = num / (unsigned __int128)b;
                if (q * (unsigned __int128)b != num) q = (q << 1) | 1, ok = ok && pux::engine::ratio(a, b) == nearest(q, -k - 1);
                else ok = ok && pux::engine::ratio(a, b) == nearest(q, -k);
            }
        expect(ok, "a / b rounded once (four frequencies)");
    }
    std::printf(g_bad ? "FAILED\n" : "ok\n");
    return g_bad ? 1 : 0;
}
