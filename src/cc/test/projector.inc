// Included by ccdiff.cpp after renderlist.inc. CcProjector and CcLensFlare
// (docs/port/cc-replacement.md, "Step 4.5.5.1").
//
// Each case builds what the function reads in the arena (operator new /
// delete, _strdup and free of both DLLs go there): fake rooms and worlds
// with their projector, material and flare lists, projectors and flares made
// by the original's own functions (the same for both runs) or as random
// words, cameras and objects as parentless scene nodes with a world
// transform. PaintProjection runs on the town line.inc loads: the box sits
// on a node polygon or anywhere in a room, small enough for the collided
// polygon pools (sphere.inc); the layers it puts on the town's polygons are
// compared and taken off again after each run. The stack is painted first:
// the materials copy a stack material's padding. Compared: the used arena,
// the deletes and frees in order, the town polygons' new layer heads, the
// result.

#include "../light.h"

namespace projector_test {

using clip_test::fresh;
using renderlist_test::rotation;

#define PJ_OPS(X)                                                                                                       \
    X(PJ_CTOR, "CcProjector::CcProjector", "??0CcProjector@@QAE@XZ")                                                    \
    X(PJ_DTOR, "CcProjector::~CcProjector", "??1CcProjector@@QAE@XZ")                                                   \
    X(PJ_ASSIGN, "CcProjector::operator=", "??4CcProjector@@QAEAAV0@ABV0@@Z")                                           \
    X(PJ_RESET, "CcProjector::ResetMembers", "?ResetMembers@CcProjector@@IAEXXZ")                                       \
    X(PJ_DETACH, "CcProjector::DetachFromRoom", "?DetachFromRoom@CcProjector@@IAEXXZ")                                  \
    X(PJ_LIGHTEN, "CcProjector::SetLighten", "?SetLighten@CcProjector@@QAEXXZ")                                         \
    X(PJ_PARTIAL, "CcProjector::SetPartial", "?SetPartial@CcProjector@@QAEXXZ")                                         \
    X(PJ_DARKEN, "CcProjector::SetDarken", "?SetDarken@CcProjector@@QAEXXZ")                                            \
    X(PJ_TEXTURE, "CcProjector::SetTexture", "?SetTexture@CcProjector@@QAEXPAVGtTexture@@@Z")                           \
    X(PJ_COLOR, "CcProjector::SetColor", "?SetColor@CcProjector@@QAEXMMM@Z")                                            \
    X(PJ_ADD, "CcProjector::AddToRoom", "?AddToRoom@CcProjector@@QAEPAV1@PAVCcRoom@@@Z")                                \
    X(PJ_ATTACH, "CcProjector::AttachToRoom", "?AttachToRoom@CcProjector@@QAEXPAVCcRoom@@@Z")                           \
    X(PJ_SETROOM, "CcProjector::SetRoom", "?SetRoom@CcProjector@@QAEXPAVCcRoom@@@Z")                                    \
    X(PJ_CAMREL, "CcProjector::GetCameraRelation", "?GetCameraRelation@CcProjector@@IAEXPAVCcCamera@@@Z")               \
    X(PJ_PAINTPROJ, "CcProjector::PaintProjection", "?PaintProjection@CcProjector@@QAEXPAPAVCcTexLayerReference@@@Z")  \
    X(PJ_PAINTOBJ, "CcProjector::PaintObject", "?PaintObject@CcProjector@@IAEXPAVCcObject@@PAPAVCcTexLayerReference@@@Z") \
    X(LF_CTOR, "CcLensFlare::CcLensFlare", "??0CcLensFlare@@QAE@PAVCcWorld@@@Z")                                        \
    X(LF_DTOR, "CcLensFlare::~CcLensFlare", "??1CcLensFlare@@QAE@XZ")                                                   \
    X(LF_ASSIGN, "CcLensFlare::operator=", "??4CcLensFlare@@QAEAAV0@ABV0@@Z")                                           \
    X(LF_SETFLARE, "CcLensFlare::SetFlareTexture", "?SetFlareTexture@CcLensFlare@@QAEXPAVGtTexture@@@Z")                \
    X(LF_SETSTAR, "CcLensFlare::SetStarTexture", "?SetStarTexture@CcLensFlare@@QAEXPAVGtTexture@@@Z")                   \
    X(LF_GETFLARE, "CcLensFlare::GetFlareTexture", "?GetFlareTexture@CcLensFlare@@QAEPAVGtTexture@@XZ")                 \
    X(LF_GETSTAR, "CcLensFlare::GetStarTexture", "?GetStarTexture@CcLensFlare@@QAEPAVGtTexture@@XZ")                    \
    X(LF_CREATE, "CcLensFlare::Create", "?Create@CcLensFlare@@SAPAV1@PAVCcWorld@@PAVGtTexture@@1@Z")
enum PjOpId {
#define PJ_ID(id, label, name) id,
    PJ_OPS(PJ_ID)
#undef PJ_ID
        PJ_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kPjOps[PJ_COUNT] = {
#define PJ_DEF(id, label, name) {label, name},
    PJ_OPS(PJ_DEF)
#undef PJ_DEF
};
static const void* g_fn[2][PJ_COUNT];
static u32 g_cov[3];  // PaintProjection / PaintObject: calls past the early return, layers made; Create: found

// The original's (setup, the same for both runs).
// The stack is painted first: the materials copy a stack material's padding.
static u32 orig(int op, void* self, const u32* a, int n) {
    srt_test::paint_stack();
    return call_thiscall(g_fn[0][op], self, a, n, nullptr);
}

static u32 g_old[8];
static int g_nold;
static float fs(double a, double b, u32 odds) { return clip_test::maybe_special(uniform(a, b), odds); }

// ---- the town's polygons (their layer heads, restored after each run) ----------------

static const int kMaxPolys = 1 << 17;
static u32* g_poly[kMaxPolys];
static u32 g_head[kMaxPolys];
static int g_npoly;
static void collect_polys() {
    static bool done;
    if (done) return;
    done = true;
    for (int i = 0; i < g_nrooms; ++i)
        for (unsigned list = 8; list <= 0x10; list += 4)
            for (char* o = *(char**)((char*)g_rooms[i].room + list); o; o = *(char**)(o + 0x104)) {
                char* mesh = *(char**)(o + 0x118);
                u32** ps = *(u32***)(o + 0x140);
                if (!mesh || !ps) continue;
                for (int k = 0; k < *(int*)(mesh + 0x118) && g_npoly < kMaxPolys; ++k) {
                    g_poly[g_npoly] = ps[k];
                    g_head[g_npoly++] = ps[k][6];
                }
            }
}
static bool in_arena(u32 p) { return p - (u32)g_arena < g_arena_cap; }

// ---- fakes -----------------------------------------------------------------------------

static u32 g_tex[4];  // texture pointers (never read)
static u32 tex() { return rnd() % 5 ? g_tex[rnd() % 4] : 0; }
// A world: materials (+0x60) and lens flares (+0x64) lists, empty or one fake entry.
static u32* new_world() {
    u32* w = fresh(0x80);
    w[0x60 / 4] = 0;
    if (rnd() & 1) {
        u32* m = fresh(0x60);
        m[0x18 / 4] = 0, m[0x1c / 4] = (u32)w;
        w[0x60 / 4] = (u32)m;
    }
    w[0x64 / 4] = 0;
    return w;
}
static u32* new_room(u32* world) {
    u32* r = fresh(0x60);
    r[0x2c / 4] = (u32)(world ? world : new_world());
    r[0x34 / 4] = 0;
    return r;
}
// A projector by the original's constructor, its fields set, in room r (by
// the original's AttachToRoom: a real material) or not.
static void* new_projector(u32* r) {
    u32* p = fresh(0xc8);
    orig(PJ_CTOR, p, nullptr, 0);
    float* f = (float*)p;
    unsigned char* b = (unsigned char*)p;
    p[0x54 / 4] = 1 + rnd() % 3;
    p[0x58 / 4] = tex();
    for (int k = 0; k < 3; ++k) f[0x5c / 4 + k] = fs(0, 1, 30);
    b[0x6c] = rnd() % 3 == 0, b[0x6d] = rnd() % 5 != 0;
    for (int k = 0; k < 3; ++k) f[0x70 / 4 + k] = uniform(-50, 50);
    rotation(f + 0x7c / 4, rnd() % 4 ? 1.0f : uniform(0.5, 2));
    for (int k = 0; k < 3; ++k) f[0xa8 / 4 + k] = fs(-3.2, 3.2, 40);
    p[0xb4 / 4] = rnd() % 7;
    f[0xb8 / 4] = fs(0.2, 6, 30), f[0xbc / 4] = fs(0.2, 6, 30), f[0xc0 / 4] = fs(0.2, 8, 30);
    f[0xc4 / 4] = fs(0, 1, 30);
    if (r) {
        const u32 a = (u32)r;
        orig(PJ_ATTACH, p, &a, 1);
        u32* m = (u32*)p[0x68 / 4];
        if (m && rnd() % 4 == 0) {  // a loaded entity record for the material (CcLoadableEntity at +0x10)
            u32* head = fresh(4);
            u32* e = fresh(0x18);
            u32* other = rnd() & 1 ? fresh(0x18) : nullptr;
            e[0] = 0, e[1] = (u32)head, e[2] = (u32)(m + 4), e[5] = (u32)other;
            if (other) other[0] = (u32)e, other[1] = (u32)head, other[2] = 0, other[5] = 0;
            *head = (u32)e;
            m[4] = (u32)e;
        }
    }
    return p;
}
// A room with 0-3 more projectors around the one under test.
static void* projector_in_room(u32* r) {
    for (int n = (int)(rnd() % 3); n > 0; --n) new_projector(r);
    void* p = new_projector(r);
    for (int n = (int)(rnd() % 2); n > 0; --n) new_projector(r);
    return p;
}
// A world with 0-4 flares (by the original's Create, textures from a small set).
static u32* flare_world() {
    u32* w = new_world();
    for (int n = (int)(rnd() % 5); n > 0; --n) {
        const u32 a[3] = {(u32)w, tex(), tex()};
        srt_test::paint_stack();
        u32* f = (u32*)((u32(__cdecl*)(u32, u32, u32))g_fn[0][LF_CREATE])(a[0], a[1], a[2]);
        // No flare material (GetStarTexture then reads no star; with a flare
        // material and no star, Create would crash).
        if (rnd() % 8 == 0) f[3] = 0, f[4] = rnd() & 1 ? f[4] : 0;
    }
    return w;
}
static u32* pick_flare(u32* w) {
    int n = 0;
    for (u32* f = (u32*)w[0x64 / 4]; f; f = (u32*)f[0]) ++n;
    if (!n) {
        u32* f = fresh(0x18);
        const u32 aw = (u32)w;
        orig(LF_CTOR, f, &aw, 1);
        return f;
    }
    u32* f = (u32*)w[0x64 / 4];
    for (int k = (int)(rnd() % (u32)n); k > 0; --k) f = (u32*)f[0];
    return f;
}

// A parentless node (CcSrtNode part) with a world transform (world hash set).
static void make_node(u32* n, float scale, float spread) {
    n[1] = 0;
    n[7] = rnd() | 1;
    float* w = (float*)(n + 0x58 / 4);
    rotation(w, scale);
    w[9] = scale, w[10] = 1.0f / (scale * scale);
    for (int k = 0; k < 3; ++k) w[11 + k] = uniform(-spread, spread);
}
// PaintObject's object: nv mesh vertices, np polygons, near the projector.
static u32* paint_object(const float* near) {
    u32* o = fresh(0x170);
    make_node(o, uniform(0.5, 2), 1);
    float* w = (float*)(o + 0x58 / 4);
    for (int k = 0; k < 3; ++k) w[11 + k] = near[k] + uniform(-6, 6);
    ((float*)o)[0x138 / 4] = fs(0.5, 12, 40);
    if (rnd() % 10 == 0) {
        o[0x118 / 4] = 0;
        return o;
    }
    const int nv = 3 + (int)(rnd() % 10), np = (int)(rnd() % 14);
    u32* mesh = fresh(0x130);
    mesh[0x118 / 4] = (u32)np;
    u32* va = fresh(4 * nv);
    for (int i = 0; i < nv; ++i) {
        u32* v = fresh(0x18);
        for (int k = 0; k < 3; ++k) ((float*)v)[k] = fs(-6, 6, 300);
        va[i] = (u32)v;
    }
    mesh[0x128 / 4] = (u32)va;
    o[0x118 / 4] = (u32)mesh;
    u32* op = fresh(4 * (np ? np : 1));
    for (int i = 0; i < np; ++i) {
        u32* q = fresh(0x1c);
        u32* mp = fresh(0x20);
        for (int k = 0; k < 3; ++k) mp[2 + k] = rnd() % nv;
        q[4] = (u32)mp;
        q[6] = 0;
        if (rnd() % 4 == 0) {  // a layer already there
            u32* l = fresh(0x48);
            l[1] = 0;
            q[6] = (u32)l;
        }
        op[i] = (u32)q;
    }
    o[0x140 / 4] = (u32)op;
    return o;
}
// A material for the paint functions (they read its colour at +0x38).
static u32* paint_material() {
    u32* m = fresh(0x60);
    for (int k = 0; k < 3; ++k) ((float*)m)[0x38 / 4 + k] = fs(0, 1, 30);
    return m;
}
static u32* refs_list() {  // CcTexLayerReference** or 0
    if (rnd() % 4 == 0) return nullptr;
    u32* h = fresh(4);
    *h = 0;
    if (rnd() & 1) {
        u32* r = fresh(8);
        r[0] = 0;
        *h = (u32)r;
    }
    return h;
}
// PaintProjection's projector in a town room: on a node polygon or anywhere.
static bool town_projector(u32* p) {
    float* f = (float*)p;
    for (int tries = 0; tries < 30; ++tries) {
        const SceneRoom& rm = g_rooms[g_room_with_nodes[rnd() % (u32)g_nrwn]];
        BspNodePoly* bp = pick_poly(rm, nullptr);
        CcCoord3d c;
        if (bp && rnd() % 5) {
            double a = unit(), b = unit();
            if (a + b > 1) a = 1 - a, b = 1 - b;
            const double off = unit() * 3 - 1.5;
            c = {(float)(bp->v0.x + (a + b) * bp->e1.x + b * bp->e2.x - bp->normal.x * off),
                 (float)(bp->v0.y + (a + b) * bp->e1.y + b * bp->e2.y - bp->normal.y * off),
                 (float)(bp->v0.z + (a + b) * bp->e1.z + b * bp->e2.z - bp->normal.z * off)};
        } else {
            point_in(rm, 0, c);
        }
        const double s = tries < 10 ? 1 : tries < 20 ? 0.4 : 0.1;
        f[0xb8 / 4] = uniform(0.2, 4) * s, f[0xbc / 4] = uniform(0.2, 4) * s, f[0xc0 / 4] = uniform(0.2, 6) * s;
        if (rnd() % 30 == 0) f[0xb8 / 4] = special();
        f[0x70 / 4] = c.x, f[0x74 / 4] = c.y, f[0x78 / 4] = c.z;
        p[2] = (u32)rm.room;
        const double reach = __builtin_sqrt((double)f[0xb8 / 4] * f[0xb8 / 4] + (double)f[0xbc / 4] * f[0xbc / 4] +
                                            (double)f[0xc0 / 4] * f[0xc0 / 4]) * 2.5 + 0.5;
        if (fits_pools(c, reach, nullptr)) return true;
    }
    return false;
}

// ---- a run ---------------------------------------------------------------------------

static int pj_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[3] = {0, 0, 0};
    int na = 0;
    bool ret_val = false, cdecl_call = false, town = false;
    switch (op) {
    case PJ_CTOR: self = fresh(0xc8), ret_val = true; break;
    case PJ_ASSIGN: self = fresh(0xc8), a[0] = (u32)fresh(0xc8), na = 1, ret_val = true; break;
    case PJ_RESET: self = fresh(0xc8); break;
    case PJ_DTOR: case PJ_DETACH: case PJ_SETROOM: case PJ_ATTACH: case PJ_ADD: {
        u32* r = new_room(nullptr);
        self = rnd() % 4 ? projector_in_room(r) : new_projector(nullptr);
        if (rnd() % 6 == 0) ((u32*)self)[0x68 / 4] = 0;  // in a room without a material
        if (op == PJ_SETROOM || op == PJ_ATTACH || op == PJ_ADD) {
            const u32 k = rnd() % 6;
            u32* t = k == 0 && op == PJ_SETROOM ? nullptr : k == 1 ? r : new_room(rnd() & 1 ? (u32*)r[0x2c / 4] : nullptr);
            if (t && t != r && rnd() & 1) new_projector(t);
            a[0] = (u32)t, na = 1;
            if (op == PJ_ADD) ret_val = true;
        }
        break;
    }
    case PJ_LIGHTEN: case PJ_PARTIAL: case PJ_DARKEN: case PJ_TEXTURE: case PJ_COLOR: {
        u32* p = fresh(0xc8);
        p[0x68 / 4] = rnd() & 1 ? (u32)fresh(0x60) : 0;
        self = p;
        if (op == PJ_TEXTURE) a[0] = tex(), na = 1;
        if (op == PJ_COLOR) {
            for (int k = 0; k < 3; ++k) a[k] = bits_of(fs(0, 1, 6));
            na = 3;
        }
        break;
    }
    case PJ_CAMREL: {
        u32* c = fresh(0x9e4);
        make_node(c, rnd() % 4 ? 1.0f : uniform(0.5, 2), 100);
        self = new_projector(nullptr), a[0] = (u32)c, na = 1;
        break;
    }
    case PJ_PAINTOBJ: {
        u32* p = (u32*)new_projector(nullptr);
        float* f = (float*)p;
        p[0x68 / 4] = (u32)paint_material();
        f[0x10 / 4] = fs(0.1, 2, 30), f[0x0c / 4] = fs(0.1, 2, 30), f[0x14 / 4] = fs(0.1, 2, 30);
        f[0x18 / 4] = fs(0.5, 12, 30);
        self = p, a[0] = (u32)paint_object(f + 0x70 / 4), a[1] = (u32)refs_list(), na = 2;
        break;
    }
    case PJ_PAINTPROJ: {
        u32* p = (u32*)new_projector(nullptr);
        p[0x68 / 4] = (u32)paint_material();
        if (!town_projector(p)) break;
        town = true;
        self = p, a[0] = (u32)refs_list(), na = 1;
        break;
    }
    case LF_CTOR: self = fresh(0x18), a[0] = (u32)flare_world(), na = 1, ret_val = true; break;
    case LF_DTOR: {
        u32* f = pick_flare(flare_world());
        if (rnd() % 8 == 0) f[4] = 0;  // no star material
        self = f;
        break;
    }
    case LF_ASSIGN: self = fresh(0x18), a[0] = (u32)fresh(0x18), na = 1, ret_val = true; break;
    case LF_SETFLARE: case LF_SETSTAR: case LF_GETFLARE: case LF_GETSTAR: {
        u32* w = new_world();
        u32* f = fresh(0x18);
        const u32 aw = (u32)w;
        orig(LF_CTOR, f, &aw, 1);
        if ((op == LF_GETFLARE || op == LF_GETSTAR) && rnd() % 4 == 0) f[3] = 0;
        self = f;
        if (op == LF_SETFLARE || op == LF_SETSTAR) a[0] = tex(), na = 1;
        else ret_val = true;
        break;
    }
    case LF_CREATE: {
        cdecl_call = true, ret_val = true;
        a[0] = (u32)flare_world(), a[1] = tex(), a[2] = tex();
        g_nold = 0;
        for (u32* f = (u32*)((u32*)a[0])[0x64 / 4]; f && g_nold < 8; f = (u32*)f[0]) g_old[g_nold++] = (u32)f;
        break;
    }
    default: break;
    }
    if (op == PJ_PAINTPROJ && !town) {
        g_arena_on = false;
        out[0] = 0xdeadu;
        return 1;
    }
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret;
    if (cdecl_call) ret = ((u32(__cdecl*)(u32, u32, u32))g_fn[v][op])(a[0], a[1], a[2]);
    else ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = w[i];
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    if (op == LF_CREATE && v == 0)
        for (int i = 0; i < g_nold; ++i)
            if (g_old[i] == ret) ++g_cov[0];
    if (op == PJ_PAINTOBJ || op == PJ_PAINTPROJ) {
        int layers = 0;
        for (int i = 0; i < g_npoly && town; ++i)
            if (g_poly[i][6] != g_head[i]) {
                out[k++] = (u32)i, out[k++] = g_poly[i][6];
                for (u32 l = g_poly[i][6]; l && in_arena(l); l = *(u32*)l) ++layers;
                g_poly[i][6] = g_head[i];
            }
        if (op == PJ_PAINTOBJ) {  // the new layers name their polygon
            u32* o = (u32*)a[0];
            u32* mesh = (u32*)o[0x118 / 4];
            for (int i = 0; mesh && i < (int)mesh[0x118 / 4]; ++i) {
                u32* q = ((u32**)o[0x140 / 4])[i];
                for (u32 l = q[6]; l && ((u32*)l)[2] == (u32)q; l = *(u32*)l) ++layers;
            }
        }
        if (v == 0) g_cov[1] += layers ? 1 : 0, g_cov[2] += (u32)layers;
    }
    return k;
}

static int run_projectors(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < PJ_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kPjOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kPjOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kPjOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kPjOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcProjector");
        return 1;
    }
    const bool town = load_scene(orig);
    if (town) collect_polys();
    for (u32& t : g_tex) t = 0x7a000000u | (rnd() & 0xfff0);
    int failures = 0;
    for (int op = 0; op < PJ_COUNT; ++op) {
        if (filter && !filter_hit(kPjOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        if (op == PJ_PAINTPROJ && !town) {
            printf("%-42s no town: skipped\n", kPjOps[op].label);
            continue;
        }
        printf("%-42s ", kPjOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == PJ_CAMREL || op == PJ_PAINTOBJ || op == PJ_PAINTPROJ || op == LF_CREATE;
        const int n = big ? iterations : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x9e0fu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = pj_run(0, op, wa, cw); })) continue;
            u32 keep[3];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = pj_run(1, op, wb, cw); });
            memcpy(g_cov, keep, sizeof keep);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                int first = -1;
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) {
                        printf("    word %d (+0x%x, from the end %d): %08x vs %08x\n", i, i * 4, na - i, wa[i], wb[i]), ++mm;
                        if (first < 0) first = i;
                    }
                for (int i = first - 8 < 0 ? 0 : first - 8; first >= 0 && i < first + 8 && i < na; ++i)
                    printf("      %4d: %08x %08x\n", i, wa[i], wb[i]);
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s", sd.n, ok ? "exact" : "DIFF", "(arena)", "");
        if (op == PJ_PAINTOBJ || op == PJ_PAINTPROJ) printf("  (%u with layers, %u layers)", g_cov[1], g_cov[2]);
        if (op == LF_CREATE) printf("  (%u found)", g_cov[0]);
        printf("\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace projector_test
using projector_test::run_projectors;
