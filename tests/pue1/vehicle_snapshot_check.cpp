// PUE1's instance (src/pue1/vehicle first on the include path; 10.4.6): tests/vehicle_snapshot_check.cpp
// against a PUE1 disc and PUE1 recordings.
// pux-vehicle-snapshot-check <disc> <town .ccf, relative to the disc> <recording.pxr>
//
// The vehicle port (src/vehicle) against snapshots of the original game
// (pxrec PXSNAP; docs/game/vehicle.md, "What offline verification has to
// capture"). For each recorded update: the car is rebuilt from its bytes
// before the update (its room through the recorded room map into the town
// loaded natively by src/cc; its vehicle record, driver and wheels from their
// blocks; the other cars as Cars, so that collisions write into them), the
// port's vehicle_update runs, and the car, its wheels, the other cars, the
// driver and the camera zoom are compared with the snapshot after the update.
// The native build computes in float (decision B): the report gives the
// updates that match bit for bit and the largest differences otherwise.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cc/gttexture.h"
#include "cc/release.h"
#include "cc/loaded.h"
#include "cc/room.h"
#include "cc/native/platform.h"
#include "formats/ccf.h"
#include "formats/files.h"
#include "vehicle/build.h"
#include "vehicle/env_base.h"
#include "vehicle/snapshots.h"

using namespace pux::pue1::vehicle;

namespace {

struct Town {
    CcWorld* world = nullptr;
    CcLoadedScene* scene = nullptr;
};

// The car's pointer fields and the words that only hold the original's
// addresses: not compared.
bool pointer_word(unsigned off) {
    return off == 0x10 || off == 0x60 || off == 0xf0 || off == 0xf4 || off == 0x100 || off == 0x123c || off == 0x1240 ||
           off == 0x1244 || off == 0x1248 || off < 0x10 || (off >= 0x14 && off < 0x20) || (off >= 0x58 && off < 0x60);
}

struct Rebuilt {
    std::unique_ptr<Car> car;
    std::vector<uint32_t> wheel_addr;
    Driver driver;
};

// A car from its 0x1250 bytes and the update's blocks.
Rebuilt rebuild(const std::vector<uint8_t>& bytes, const Update& u, const Snapshots& s, const Town& t, bool with_wheels) {
    Rebuilt r;
    r.car = std::make_unique<Car>();
    Car& c = *r.car;
    std::memcpy(c.raw, bytes.data(), kCarSize);
    // The rigid body's fields (not its vtable pointer, ODE count and state offset).
    for (unsigned off = kBody + 0xc; off < kBodyEnd; off += 4) field<uint32_t>(c, off) = word(bytes, off);
    const uint32_t room = word(bytes, 0x123c);
    if (room == s.world) c.room = t.world;  // the world has no file reference (-1)
    else if (auto it = s.room_refs.find(room); it != s.room_refs.end()) c.room = t.scene->GetRoomByReference(it->second);
    if (auto it = s.records.find(word(bytes, 0xf0)); it != s.records.end()) c.record = it->second.data();
    if (const Block* d = u.find(Mem::Driver, word(bytes, 0xf4))) std::memcpy(r.driver.raw, d->bytes.data(), std::min<size_t>(kDriverSize, d->bytes.size()));
    c.driver = &r.driver;
    if (with_wheels)
        for (uint32_t w = word(bytes, 0x100); w && c.nwheels < 4;) {
            const Block* b = u.find(Mem::Wheel, w);
            if (!b) break;
            Wheel& wh = c.wheels[c.nwheels++];
            std::memcpy(wh.raw, b->bytes.data(), kWheelSize);
            wh.node = word(b->bytes, 0x0c) ? &wh : nullptr;  // present or not; never dereferenced here
            wh.skid = word(b->bytes, 0x48) ? &wh : nullptr;
            r.wheel_addr.push_back(w);
            w = word(b->bytes, 0);
        }
    return r;
}

struct HarnessEnv : EnvBase {
    const Update* u = nullptr;
    const Snapshots* s = nullptr;
    Car* self = nullptr;
    std::vector<Car*> others;  // in list order, with their addresses
    std::vector<uint32_t> other_addr;
    int restarts = 0, prop_hits = 0;
    const std::vector<SpawnPoint>* spawns = nullptr;

    // 0x42c470(driver, 0.0): the game restarts the car synchronously (0x41d470: a
    // spawn point, the farthest from the others or rand()), the car's slot +0x14
    // teleports it. The point is the one the original chose: the spawn whose
    // teleport lands nearest the car's position after the update.
    void restart(Car& car, float mode) {
        if (mode != 0.0f || !spawns || spawns->empty()) return;
        ++restarts;
        float post[3];
        std::memcpy(post, &u->post[0x1190], 12);
        const SpawnPoint* best = nullptr;
        double best_d = 1e30;
        for (const SpawnPoint& sp : *spawns) {
            auto trial = std::make_unique<Car>();
            trial->body = car.body;
            trial->record = car.record;
            std::memcpy(trial->raw, car.raw, kCarSize);
            car_spawn<float>(*trial, &sp);
            double d = 0;
            for (int c = 0; c < 3; ++c) d += (double((&trial->body.pos.x)[c]) - post[c]) * (double((&trial->body.pos.x)[c]) - post[c]);
            if (d < best_d) best_d = d, best = &sp;
        }
        car_spawn<float>(car, best);
    }
    int update_game_mode() {
        const Block* g = u->find(Mem::Game);
        return g ? int(word(g->bytes, 0)) : 1;
    }
    int update_gear_count() { return s->gears.size() >= 12 ? int(word(s->gears, 8)) : 2; }
    float update_gear_ratio(int i) {
        float f = i ? 1.0f : 0.5f;
        if (s->gears.size() >= 8) std::memcpy(&f, &s->gears[unsigned(i) * 4], 4);
        return f;
    }
    // The pumps: handles are the original's node addresses.
    void* update_next_pump(Car&, void* prev) {
        uint32_t next = 0;
        if (!prev) {
            for (const Block& b : u->before)
                if (b.tag == Mem::PumpNode) return reinterpret_cast<void*>(uintptr_t(b.addr));
        } else if (const Block* b = u->find(Mem::PumpNode, uint32_t(reinterpret_cast<uintptr_t>(prev)))) {
            next = word(b->bytes, 8);
        }
        return next ? reinterpret_cast<void*>(uintptr_t(next)) : nullptr;
    }
    bool update_pump_position(void* pump, CcPosition& p) {
        const Block* n = u->find(Mem::PumpNode, uint32_t(reinterpret_cast<uintptr_t>(pump)));
        const Block* node = n ? u->find(Mem::Pump, word(n->bytes, 4)) : nullptr;
        if (!node) return false;
        std::memcpy(&p.pos, node->bytes.data() + 0x84, 12);  // the node's world position
        return true;
    }
    float update_fuel_price(Car&) {
        float f = 1;
        if (const Block* l = u->find(Mem::Level)) std::memcpy(&f, l->bytes.data(), 4);
        return f;
    }
    template <class Fn>
    void collide_bodies(Car& car, Fn fn) {
        fn(Body::of(car));
        for (Car* o : others) fn(Body::of(*o));
    }
};

struct Diff {
    int words = 0;
    double worst = 0;  // largest |a - b| / max(1, |b|) over the float words
    unsigned worst_off = 0;
};
void compare_words(const uint8_t* ours, const uint8_t* theirs, unsigned n, bool car, Diff& d, unsigned base = 0) {
    for (unsigned off = 0; off + 4 <= n; off += 4) {
        if (car && pointer_word(base + off)) continue;
        uint32_t a, b;
        std::memcpy(&a, ours + off, 4);
        std::memcpy(&b, theirs + off, 4);
        if (a == b) continue;
        ++d.words;
        float fa, fb;
        std::memcpy(&fa, &a, 4);
        std::memcpy(&fb, &b, 4);
        const double e = std::fabs(double(fa) - fb) / std::max(1.0, std::fabs(double(fb)));
        if (!(e <= d.worst)) d.worst = e, d.worst_off = base + off;
    }
}
// The car as the original lays it out: the raw block with the body's fields put back.
std::vector<uint8_t> flatten(Car& c) {
    std::vector<uint8_t> b(c.raw, c.raw + kCarSize);
    for (unsigned off = kBody + 0xc; off < kBodyEnd; off += 4) std::memcpy(&b[off], &field<uint32_t>(c, off), 4);
    return b;
}

}  // namespace

static int check_main(int argc, char** argv) {
    pux::cc::g_pue1 = true;  // PUE1's engine (src/cc/release.h)
    if (argc != 4) {
        std::fprintf(stderr, "usage: %s <disc> <town .ccf relative to the disc> <recording.pxr>\n", argv[0]);
        return 2;
    }
    Snapshots s;
    std::string err;
    if (!read_snapshots(argv[3], s, err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 2;
    }
    Town t;
    char* path = new char[4096];
    std::snprintf(path, 4096, "%s/%s", argv[1], argv[2]);
    t.world = new CcWorld;
    t.scene = t.world->LoadScene(path, new GtTextureGroup(nullptr), 0, nullptr);
    if (!t.scene) {
        std::fprintf(stderr, "%s: LoadScene failed\n", path);
        return 2;
    }
    std::printf("%zu updates, %zu rooms mapped, %zu vehicle records\n", s.updates.size(), s.room_refs.size(), s.records.size());
    // The town's spawn points (SPWN markers), for restarts.
    std::vector<SpawnPoint> spawns;
    {
        const auto data = pux::read_file(path);
        const auto scene = pux::ccf::parse(data, argv[2]);
        for (const auto& n : scene.nulls)
            if (auto mk = pux::ccf::marker(n); mk && mk->kind == pux::ccf::MarkerKind::Spawn) {
                SpawnPoint sp;
                sp.pos = {n.srt.t[0], n.srt.t[1], n.srt.t[2]};
                sp.room = t.scene->GetRoomByReference(int(n.room));
                for (int r = 0; r < 3; ++r)
                    for (int c = 0; c < 3; ++c) sp.rot.m[r * 3 + c] = n.srt.rot[size_t(r)][size_t(c)];
                sp.rot.scale = sp.rot.inv_scale2 = 1;
                spawns.push_back(sp);
            }
    }

    int exact = 0, restarts = 0, compared = 0, no_record = 0;
    Diff total;
    std::map<unsigned, int> offsets;  // car offsets that differ, and how often
    // Per kind of update (from the snapshots): how many, how many exact, the car offsets that differ.
    struct Kind {
        int n = 0, exact = 0;
        std::map<unsigned, int> offs;
    };
    std::map<std::string, Kind> kinds;
    for (size_t i = 0; i < s.updates.size(); ++i) {
        const Update& u = s.updates[i];
        if (u.post.size() != kCarSize) continue;
        Rebuilt self = rebuild(u.pre, u, s, t, true);
        if (!self.car->record) {  // not in the recording (pxrec's event mode before the fix)
            ++no_record;
            continue;
        }
        HarnessEnv env;
        env.u = &u, env.s = &s, env.self = self.car.get();
        env.spawns = &spawns;
        std::vector<Rebuilt> others;
        for (const Block& b : u.before)
            if (b.tag == Mem::Object && b.bytes.size() == kCarSize) {
                others.push_back(rebuild(b.bytes, u, s, t, false));
                env.others.push_back(others.back().car.get());
                env.other_addr.push_back(b.addr);
            }
        if (const Block* g = u.find(Mem::Game)) {
            for (const Block& b : u.before)
                if (b.tag == Mem::Game && b.addr == g->addr + 0x1010) std::memcpy(&env.zoom, b.bytes.data(), 4);  // +0x12b0
            for (const Block& b : u.before)
                if (b.tag == Mem::Game && b.addr == g->addr + 0x1040) self.car->player = word(b.bytes, 0) == u.car;  // +0x12e0
        }
        vehicle_update<float>(*self.car, env);
        restarts += env.restarts;  // compared like the others
        ++compared;
        Diff d;
        const std::vector<uint8_t> ours = flatten(*self.car);
        compare_words(ours.data(), u.post.data(), kCarSize, true, d);
        for (unsigned off = 0; off < kCarSize; off += 4) {
            if (pointer_word(off)) continue;
            if (std::memcmp(&ours[off], &u.post[off], 4)) ++offsets[off];
        }
        for (int k = 0; k < self.car->nwheels; ++k)
            if (const Block* b = u.find(Mem::Wheel, self.wheel_addr[size_t(k)], true)) compare_words(self.car->wheels[k].raw, b->bytes.data(), kWheelSize, false, d);
        for (size_t k = 0; k < others.size(); ++k)
            if (const Block* b = u.find(Mem::Object, env.other_addr[k], true)) {
                const std::vector<uint8_t> o = flatten(*others[k].car);
                compare_words(o.data(), b->bytes.data(), kCarSize, true, d);
            }
        if (const Block* b = u.find(Mem::Driver, word(u.pre, 0xf4), true)) compare_words(self.driver.raw, b->bytes.data(), unsigned(std::min<size_t>(kDriverSize, b->bytes.size())), false, d);
        exact += d.words == 0;
        {
            std::string k;
            bool car_hit = false;
            for (const Block& b : u.before)
                if (b.tag == Mem::Object && b.bytes.size() == kCarSize)
                    if (const Block* a = u.find(Mem::Object, b.addr, true); a && a->bytes != b.bytes) car_hit = true;
            float d2 = 0;
            for (unsigned c = 0; c < 3; ++c) {
                float x, y;
                std::memcpy(&x, &u.pre[0x1190 + 4 * c], 4);
                std::memcpy(&y, &u.post[0x1190 + 4 * c], 4);
                d2 += (x - y) * (x - y);
            }
            if (car_hit) k += "car-car contact ";
            if (car_hit && std::getenv("PUX_SNAP_SHOW"))
                for (unsigned off = 0; off < kCarSize; off += 4)
                    if (!pointer_word(off) && std::memcmp(&ours[off], &u.post[off], 4))
                        std::printf("    car-car update %zu car %08x +0x%x: ours %08x, the original's %08x (before %08x); controls %08x %08x %08x %08x\n", i, u.car, off,
                                    word(ours, off), word(u.post, off), word(u.pre, off), word(u.pre, 0x104), word(u.pre, 0x108), word(u.pre, 0x10c), word(u.pre, 0x110));
            if (u.post[0x15e]) k += "refuelling ";
            if (d2 > 25) k += "teleport (restart) ";
            if (u.post[0x15c] && !car_hit) k += "other object ";
            if (k.empty()) k = "no event ";
            Kind& kd = kinds[k];
            ++kd.n;
            kd.exact += d.words == 0;
            for (unsigned off = 0; off < kCarSize; off += 4)
                if (!pointer_word(off) && std::memcmp(&ours[off], &u.post[off], 4)) ++kd.offs[off];
        }
        total.words += d.words;
        if (d.worst > total.worst) total.worst = d.worst, total.worst_off = d.worst_off;
        if (d.words && i < 2000 && compared <= 5)
            std::printf("  update %zu (car %08x): %d words differ, worst %.3g at +0x%x\n", i, u.car, d.words, d.worst, d.worst_off);
    }
    std::printf("compared %d updates (%d with a restart, %d skipped without their car's vehicle record): %d bit for bit; largest relative difference %.3g (+0x%x)\n",
                compared, restarts, no_record, exact, total.worst, total.worst_off);
    int shown = 0;
    for (const auto& [off, n] : offsets)
        if (shown++ < 24) std::printf("  car +0x%04x differs in %d updates\n", off, n);
    for (const auto& [k, kd] : kinds) {
        std::printf("  %-28s %5d updates, %5d bit for bit; car fields differing:", k.c_str(), kd.n, kd.exact);
        for (const auto& [off, n] : kd.offs) std::printf(" +0x%x (%d)", off, n);
        std::printf("\n");
    }
    // Gross errors (a wrong field or a wrong formula) are far above float rounding.
    const bool ok = compared > 0 && total.worst < 1e-3;
    std::printf(ok ? "ok\n" : "FAILED\n");
    return ok ? 0 : 1;
}

// On a stack inside the arena, as pux-game runs the game: the check keeps the
// original's objects on its stack, and their pointers are 32-bit arena offsets
// (src/cc/native/stack.cpp; Linux and macOS x86-64 have their stacks far away).
int main(int argc, char** argv) {
    struct Args {
        int argc;
        char** argv;
        int r;
    } a{argc, argv, 0};
    pux::cc::native::run_on_stack(
        [](void* p) {
            auto* a = static_cast<Args*>(p);
            a->r = check_main(a->argc, a->argv);
        },
        &a, 64ul << 20);
    return a.r;
}
