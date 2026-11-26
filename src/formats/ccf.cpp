// Mirrors the read order of CcRoom::LoadScene (Cc.dll 0x10021d20); the
// reference implementation is tools/ccf.py.
#include "formats/ccf.h"

#include <algorithm>
#include <cstdio>

#include "formats/reader.h"

namespace pux::ccf {
namespace {

constexpr uint32_t kVersion = 0x98092901;

std::string hex4(uint16_t t) {
    char b[8];
    std::snprintf(b, sizeof b, "%04x", t);
    return b;
}

// One chunk: u16 tag, u32 length including the 6-byte header.
struct Chunk {
    uint16_t tag = 0;
    Reader r;

    void done() const {
        if (!r.empty()) r.fail(std::to_string(r.left()) + " unread bytes");
    }
};

Chunk open(Reader& parent) {
    if (parent.left() < 6) parent.fail("no room for a chunk header");
    uint16_t tag = parent.u16();
    uint32_t len = parent.u32();
    if (len < 6 || len - 6 > parent.left())
        parent.fail("bad length " + std::to_string(len) + " for chunk " + hex4(tag));
    return Chunk{tag, Reader(parent.take(len - 6), parent.where() + "/" + hex4(tag))};
}

Chunk open(Reader& parent, uint16_t expect) {
    Chunk c = open(parent);
    if (c.tag != expect) c.r.fail("expected " + hex4(expect));
    return c;
}

std::string string(Chunk c) {  // 0xF020: u32 length incl. NUL, bytes
    uint32_t n = c.r.u32();
    auto s = c.r.take(n);
    c.done();
    std::string out(s.begin(), s.end());
    while (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

Vec3 vec3(Chunk c) {  // 0xF030 colour / 0xF040 vector
    Vec3 v{c.r.f32(), c.r.f32(), c.r.f32()};
    c.done();
    return v;
}

Name name(Chunk c) {  // 0xF010
    Name n;
    n.name = string(open(c.r, 0xF020));
    n.prefix = string(open(c.r, 0xF020));
    c.done();
    return n;
}

void rotation(Chunk c, Srt& s) {  // 0xF070
    Chunk in = open(c.r);
    if (in.tag == 0xF040) {
        s.rot_is_matrix = false;
        s.rot_raw = vec3(std::move(in));
    } else if (in.tag == 0xF050) {
        for (auto& row : s.rot) row = vec3(open(in.r, 0xF040));
        in.done();
    } else {
        in.r.fail("unknown rotation chunk");
    }
    c.done();
}

Srt srt(Reader& r) {
    Srt s;
    s.t = vec3(open(r, 0xF040));
    s.scale = r.f32();
    rotation(open(r, 0xF070), s);
    return s;
}

// Returns the node's index in `tree` (children are read first, as in the file).
int32_t bsp(Chunk c, Stats& st, BspTree& tree) {  // 0xF0C0
    ++st.bsp_nodes;
    const auto self = int32_t(tree.nodes.size());
    tree.nodes.emplace_back();
    int32_t child[2] = {-1, -1};
    for (int side = 0; side < 2; ++side)
        if (c.r.u32()) child[side] = bsp(open(c.r, 0xF0C0), st, tree);
    BspNode& n = tree.nodes[size_t(self)];
    n.negative = child[0];
    n.positive = child[1];
    n.normal = vec3(open(c.r, 0xF040));
    n.point = vec3(open(c.r, 0xF040));
    while (!c.r.empty()) {
        Chunk p = open(c.r, 0xF0C1);
        BspPoly bp;
        bp.area_normal = vec3(open(p.r, 0xF040));
        bp.normal = vec3(open(p.r, 0xF040));
        bp.v0 = vec3(open(p.r, 0xF040));
        bp.e1 = vec3(open(p.r, 0xF040));
        bp.e2 = vec3(open(p.r, 0xF040));
        bp.polygon = p.r.u32();
        bp.object = p.r.u32();
        p.done();
        tree.nodes[size_t(self)].polys.push_back(bp);
        ++st.bsp_polys;
    }
    return self;
}

std::vector<BspTree> bsp_list(Chunk c, Stats& st) {
    std::vector<BspTree> out;
    while (!c.r.empty()) {
        out.emplace_back();
        bsp(open(c.r, 0xF0C0), st, out.back());
    }
    return out;
}

void append(std::vector<BspTree>& to, std::vector<BspTree> from) {
    for (auto& t : from) to.push_back(std::move(t));
}

Room room(Chunk& c, Stats& st) {  // 0x1100
    Room rm;
    rm.name = name(open(c.r, 0xF010));
    rm.ref = c.r.u32();
    while (!c.r.empty()) {
        Chunk k = open(c.r);
        if (k.tag == 0x1200) append(rm.bsp, bsp_list(std::move(k), st));
        else if (k.tag == 0x1201) append(rm.bsp2, bsp_list(std::move(k), st));
        else if (k.tag == 0xF0C0) { rm.bsp.emplace_back(); bsp(std::move(k), st, rm.bsp.back()); }
        else k.r.fail("unknown tag in room");
    }
    return rm;
}

Material material(Chunk& c) {  // 0x2100
    Material m;
    m.name = name(open(c.r, 0xF010));
    m.ref = c.r.u32();
    while (!c.r.empty()) {
        Chunk k = open(c.r);
        switch (k.tag) {
            case 0x2110: m.texture = string(open(k.r)); break;
            case 0x2140:
                m.colour1 = vec3(open(k.r, 0xF030));
                m.colour2 = vec3(open(k.r, 0xF030));
                m.f2140 = k.r.f32();
                break;
            case 0x2150: m.p2150 = {k.r.u8(), k.r.u8(), k.r.u32()}; break;
            case 0x2152: k.r.u32(); k.r.f32(); k.r.f32(); break;
            case 0x2153: k.r.u32(); k.r.f32(); k.r.f32(); k.r.f32(); break;
            default: k.r.fail("unknown tag in material");
        }
        k.done();
    }
    return m;
}

Mesh mesh(Chunk& c, Stats& st) {  // 0x3100
    Mesh m;
    m.name = name(open(c.r, 0xF010));
    m.ref = c.r.u32();
    m.flag_a = c.r.u8();
    m.flag_b = c.r.u8();
    m.parent = c.r.u32();
    m.srt = srt(c.r);
    while (!c.r.empty()) {
        Chunk k = open(c.r);
        if (k.tag == 0x3110) {
            Vertex v;
            v.pos = vec3(open(k.r, 0xF040));
            while (!k.r.empty()) {
                Chunk a = open(k.r);
                if (a.tag == 0xF030) v.colour = vec3(std::move(a));
                else if (a.tag == 0xF040) v.normal = vec3(std::move(a));
                else if (a.tag == 0x4500) { a.r.u32(); a.done(); }  // not read by the engine
                else a.r.fail("unknown tag in vertex");
            }
            m.vertices.push_back(v);
        } else if (k.tag == 0x3120) {
            Triangle t;
            t.v = {k.r.u32(), k.r.u32(), k.r.u32()};
            t.material = k.r.u32();
            while (!k.r.empty()) {
                Chunk a = open(k.r);
                if (a.tag == 0xF060) {
                    t.has_uv = true;
                    for (auto& uv : t.uv) uv = {a.r.f32(), a.r.f32()};
                    a.done();
                } else if (a.tag == 0xF090) {
                    t.paint_kind = a.r.u32();
                    if (t.paint_kind == 1) {
                        t.paint[0] = t.paint[1] = t.paint[2] = vec3(open(a.r, 0xF030));
                    } else if (t.paint_kind == 3 || t.paint_kind == 4) {
                        for (auto& p : t.paint) p = vec3(open(a.r, 0xF030));
                    } else {
                        a.r.fail("paint kind " + std::to_string(t.paint_kind));
                    }
                    a.done();
                } else {
                    a.r.fail("unknown tag in triangle");
                }
            }
            for (uint32_t i : t.v)
                if (i >= m.vertices.size()) k.r.fail("vertex index out of range");
            m.triangles.push_back(t);
        } else if (k.tag == 0xF0A0) {
            k.r.u32();
            k.done();
        } else if (k.tag == 0xF0B2) {
            k.r.u8();
            k.done();
        } else if (k.tag == 0xF0D0) {
            m.lod.enabled = k.r.u32() != 0;
            m.lod.min_dist = k.r.f32();
            m.lod.max_dist = k.r.f32();
            k.done();
        } else {
            k.r.fail("unknown tag in mesh");
        }
    }
    st.vertices += m.vertices.size();
    st.triangles += m.triangles.size();
    return m;
}

void null_body(Chunk& c, Node& n) {
    while (!c.r.empty()) {
        Chunk k = open(c.r, 0x4210);
        uint32_t size = k.r.u32();
        auto d = k.r.take(size);
        n.data.assign(d.begin(), d.end());
        k.done();
    }
}

void light_body(Chunk& c, Node& n) {
    while (!c.r.empty()) {
        Chunk k = open(c.r);
        switch (k.tag) {
            case 0x4320:
                for (int i = 0; i < 4; ++i) k.r.f32();
                if (!k.r.empty()) { string(open(k.r)); string(open(k.r)); }
                break;
            case 0x4311: k.r.u8(); [[fallthrough]];
            case 0x4310:
                k.r.f32();
                n.light_colour = vec3(open(k.r, 0xF030));
                k.r.f32();
                k.r.f32();
                if (!k.r.empty()) string(open(k.r));
                break;
            case 0x4330: vec3(open(k.r, 0xF040)); k.r.f32(); k.r.f32(); break;
            case 0xF0B0: k.r.u32(); break;
            default: k.r.fail("unknown tag in light");
        }
        k.done();
    }
}

}  // namespace

std::optional<Marker> marker(const Node& n) {
    const auto& d = n.data;
    if (d.size() < 4) return std::nullopt;
    const std::string magic(d.begin(), d.begin() + 4);
    Marker m{};
    if (magic == "PKP1") { m.kind = MarkerKind::Pickup; m.has_lists = true; }
    else if (magic == "PKP0") m.kind = MarkerKind::Pickup;
    else if (magic == "DRP0") { m.kind = MarkerKind::Drop; m.has_lists = true; }
    else if (magic == "DRP1") m.kind = MarkerKind::Drop;  // its lists are ignored by the game
    else if (magic == "SPWN") m.kind = MarkerKind::Spawn;
    else if (magic == "FUEL") m.kind = MarkerKind::Fuel;
    else if (magic == "AIP0") m.kind = MarkerKind::Ai;
    else return std::nullopt;
    if (m.has_lists) {
        auto read_list = [&](size_t flag_at, bool& has, std::vector<std::string>& out) {
            if (d.size() <= flag_at || !d[flag_at]) return;
            has = true;
            std::string cur;
            for (size_t i = flag_at + 1; i < std::min(d.size(), flag_at + 257) && d[i]; ++i) {
                const char c = char(d[i]);
                if (c == '\r' || c == '\n') { if (!cur.empty()) out.push_back(cur); cur.clear(); }
                else cur += c;
            }
            if (!cur.empty()) out.push_back(cur);
        };
        read_list(4, m.has_allow, m.allow);
        read_list(0x105, m.has_deny, m.deny);
    }
    return m;
}

const Mesh* Scene::mesh_by_ref(uint32_t ref) const {
    for (const auto& m : meshes)
        if (m.ref == ref) return &m;
    return nullptr;
}

const Material* Scene::material_by_ref(uint32_t ref) const {
    for (const auto& m : materials)
        if (m.ref == ref) return &m;
    return nullptr;
}

Scene parse(std::span<const uint8_t> data, const std::string& where) {
    Reader top(data, where);
    auto magic = top.take(4);
    if (std::string(magic.begin(), magic.end()) != "CcFf") top.fail("not a CcFf file");
    if (top.u32() != kVersion) top.fail("unknown version");
    Chunk root = open(top, 0x0001);
    if (!top.empty()) top.fail("data after the scene chunk");

    Scene s;
    while (!root.r.empty()) {
        Chunk sec = open(root.r);
        while (!sec.r.empty()) {
            Chunk c = open(sec.r);
            if (sec.tag == 0x1000 && c.tag == 0x1100) {
                s.rooms.push_back(room(c, s.stats));
            } else if (sec.tag == 0x2000 && c.tag == 0x2100) {
                s.materials.push_back(material(c));
            } else if (sec.tag == 0x3000 && c.tag == 0x3100) {
                s.meshes.push_back(mesh(c, s.stats));
            } else if (sec.tag == 0x3000 && (c.tag == 0x4200 || c.tag == 0x4300)) {
                Node n;
                n.name = name(open(c.r, 0xF010));
                n.ref = c.r.u32();
                c.r.u32();  // ignored by the loader
                n.parent = c.r.u32();
                n.srt = srt(c.r);
                if (c.tag == 0x4200) { null_body(c, n); s.null_blueprints.push_back(std::move(n)); }
                else { light_body(c, n); s.light_blueprints.push_back(std::move(n)); }
            } else if (sec.tag == 0x4000 && c.tag == 0x4100) {
                Object o;
                o.name = name(open(c.r, 0xF010));
                o.ref = c.r.u32();
                o.mesh = c.r.u32();
                o.room = c.r.u32();
                o.parent = c.r.u32();
                o.flag = c.r.u8();
                o.portal_type = c.r.u32();
                o.portal_room = c.r.u32();
                o.srt = srt(c.r);
                while (!c.r.empty()) {
                    Chunk k = open(c.r);
                    if (k.tag == 0x4101) bsp_list(std::move(k), s.stats);  // dynamic BSP: not kept
                    else if (k.tag == 0xF0B0 || k.tag == 0xF0B1) { k.r.u32(); k.done(); }
                    else k.r.fail("unknown tag in object");
                }
                s.objects.push_back(std::move(o));
            } else if (sec.tag == 0x4000 && (c.tag == 0x4200 || c.tag == 0x4300)) {
                Node n;
                n.name = name(open(c.r, 0xF010));
                n.ref = c.r.u32();
                n.room = c.r.u32();
                n.parent = c.r.u32();
                n.srt = srt(c.r);
                if (c.tag == 0x4200) { null_body(c, n); s.nulls.push_back(std::move(n)); }
                else { light_body(c, n); s.lights.push_back(std::move(n)); }
            } else {
                c.r.fail("unknown chunk in section " + hex4(sec.tag));
            }
            c.done();
        }
    }
    return s;
}

}  // namespace pux::ccf
