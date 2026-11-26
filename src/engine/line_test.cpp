#include "engine/line_test.h"

#include <algorithm>
#include <cmath>

namespace pux::engine {
namespace {

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 add(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 mul(const Vec3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

constexpr float kEps = 1e-6f;  // TraceBspNode's plane tolerance

// One-sided segment/triangle test: the segment p0 + t*d (t in [0, 1]) must go
// from the negative to the positive side of the polygon's plane and cross it
// inside the triangle. Returns t, or a negative value for no hit.
float hit_polygon(const ccf::BspPoly& p, const Vec3& p0, const Vec3& d) {
    const float dn = dot(d, p.normal);
    if (dn <= 0) return -1;
    const float ds = dot(sub(p0, p.v0), p.normal);  // signed distance of the start
    if (ds > kEps || ds + dn < -kEps) return -1;    // start must be behind, end in front
    const float t = -ds / dn;
    if (t < 0 || t > 1) return -1;
    const Vec3 h = add(p0, mul(d, t));
    const Vec3 v1 = add(p.v0, p.e1), v2 = add(v1, p.e2);
    const Vec3 tri[3] = {p.v0, v1, v2};
    const float tol = -kEps * dot(p.area_normal, p.area_normal);
    for (int k = 0; k < 3; ++k) {
        const Vec3& a = tri[k];
        const Vec3& b = tri[(k + 1) % 3];
        if (dot(cross(sub(b, a), sub(h, a)), p.area_normal) < tol) return -1;
    }
    return t;
}

}  // namespace

LineTest::LineTest(const ccf::Scene& scene) : scene_(scene) {
    for (size_t i = 0; i < scene.rooms.size(); ++i) {
        rooms_[scene.rooms[i].ref] = int(i);
        for (const auto& t : scene.rooms[i].bsp)
            for (const auto& n : t.nodes) polygons_ += n.polys.size();
    }
    for (const auto& o : scene.objects) objects_[o.ref] = &o;
}

int LineTest::room_index(uint32_t ref) const {
    auto it = rooms_.find(ref);
    return it == rooms_.end() ? -1 : it->second;
}

// PhLine::TraceBspNode (0x10035380), ported literally. S, E: the segment's
// end points, D = E - S; [ta, tb]: the part of the segment this node covers.
// The crossing parameter tm comes from the whole segment. The near child gets
// [ta, min(tm, tb)], the far child [max(tm, ta), tb]. A node's polygons are
// tested only where the segment crosses (or touches) the node plane and tm is
// nearer than the best hit; a hit is recorded at tm, first polygon only.
void LineTest::trace(const ccf::BspTree& tree, int32_t ni, const Vec3& S, const Vec3& D, float ta, float tb,
                     Hit& best) const {
    if (ni < 0) return;
    const ccf::BspNode& n = tree.nodes[size_t(ni)];
    const Vec3 E = add(S, D);
    const Vec3 sp = sub(S, n.point), ep = sub(E, n.point);
    const float d0 = dot(sp, n.normal);
    const float d1 = dot(ep, n.normal);
    const float tm = d0 / (d0 - d1);
    if (ta <= tm) trace(tree, d0 < 0 ? n.negative : n.positive, S, D, ta, std::min(tm, tb), best);
    if (((0 <= d0) != (0 <= d1) || std::fabs(d0) < kEps || std::fabs(d1) < kEps) && tm < best.t) {
        for (const auto& p : n.polys) {
            const Vec3& N = p.normal;
            if (dot(N, D) < 0) continue;  // NaN passes, as in the original
            if (!(-dot(sp, N) >= -kEps)) continue;        // start behind (node point, polygon normal)
            if (!(-dot(ep, N) <= kEps)) continue;         // end in front (or within 1e-6)
            const Vec3 a = sub(p.v0, S);
            const Vec3& e1 = p.e1;
            const Vec3& e2 = p.e2;
            const Vec3 e3{-e1[0] - e2[0], -e1[1] - e2[1], -e1[2] - e2[2]};
            const Vec3 c1 = cross(e1, D);
            const float f1 = dot(c1, a);
            if ((0 < f1) == (0 < dot(c1, e2) + f1)) continue;
            const Vec3 c2 = cross(e2, D);
            const float f2 = dot(c2, a);
            if ((0 < f2) == (0 < f2 - dot(c2, e3))) continue;
            const Vec3 c3 = cross(e3, D);
            const float f3 = dot(c3, a);
            if ((0 < f3) == (0 < dot(c3, e1) + f3)) continue;
            best.t = tm;
            best.object = p.object;
            best.found = true;
            break;
        }
    }
    if (tb <= tm) return;
    trace(tree, 0 <= d1 ? n.positive : n.negative, S, D, std::max(tm, ta), tb, best);
}

bool LineTest::hits(int room, const Vec3& a, const Vec3& b) const { return follow(room, a, b, false); }

bool LineTest::hits_brute_force(int room, const Vec3& a, const Vec3& b) const { return follow(room, a, b, true); }

bool LineTest::follow(int room, const Vec3& a, const Vec3& b, bool brute_force) const {
    Vec3 start = a;
    for (int hop = 0; hop < 32; ++hop) {  // a long segment can cross several rooms
        if (room < 0 || size_t(room) >= scene_.rooms.size()) return false;
        const Vec3 d = sub(b, start);
        if (dot(d, d) == 0) return false;
        Hit best;
        best.t = 3.4e38f;  // FLT_MAX, as GetBspCollision starts
        for (const auto& tree : scene_.rooms[size_t(room)].bsp) {
            if (tree.nodes.empty()) continue;
            if (!brute_force) {
                trace(tree, 0, start, d, 0, 1, best);
                continue;
            }
            for (const auto& n : tree.nodes)
                for (const auto& p : n.polys) {
                    const float t = hit_polygon(p, start, d);
                    if (t >= 0 && t < best.t) best = {t, p.object, true};
                }
        }
        if (!best.found) return false;
        auto it = objects_.find(best.object);
        const ccf::Object* o = it == objects_.end() ? nullptr : it->second;
        if (!o || !o->is_portal() || !o->flag) return true;  // a wall, ground, anything solid
        const int dest = room_index(o->portal_room);
        if (dest < 0 || dest == room) return true;
        start = add(start, mul(d, best.t));  // continue behind the portal
        room = dest;
    }
    return true;
}

}  // namespace pux::engine
