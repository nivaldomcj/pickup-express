// Included by ccdiff.cpp after geometry.inc. CcSortObject, CcCustomObject
// and CcObject (docs/port/cc-replacement.md, "Step 4.4.4"), in the mesh test's arena.
//
// Each case builds a small world in the arena with the original's functions
// (the same in both runs): 1-3 rooms, 1-4 materials, 1-3 meshes out of build
// state (portal, backdrop or plain), 2-6 objects attached to rooms (some
// children of others, some with a dynamic BSP, a CcLoadedObject record, links
// on their object polygons, a moved or axis-angle transform), 1-2 loose
// objects (a mesh but no room) and 0-3 custom objects. Objects and custom
// objects come from either DLL's constructor in our run. Then one function
// runs, from the original in one run and ours in the other, and the arena,
// the deletes, the result and ST(0) are compared, vftables as tokens.
// CalcBox, AddToBspList and the getters also run on the town's objects.

#include "../object.h"

namespace obj_test {

#define OBJ_OPS(X)                                                                                                  \
    X(SO_CTOR, "CcSortObject::CcSortObject", "??0CcSortObject@@QAE@XZ")                                             \
    X(SO_COPY, "CcSortObject::CcSortObject(const&)", "??0CcSortObject@@QAE@ABV0@@Z")                                \
    X(SO_ASSIGN, "CcSortObject::operator=", "??4CcSortObject@@QAEAAV0@ABV0@@Z")                                     \
    X(CO_CTOR, "CcCustomObject::CcCustomObject", "??0CcCustomObject@@QAE@XZ")                                       \
    X(CO_COPY, "CcCustomObject::CcCustomObject(const&)", "??0CcCustomObject@@QAE@ABV0@@Z")                          \
    X(CO_DTOR, "CcCustomObject::~CcCustomObject", "??1CcCustomObject@@UAE@XZ")                                      \
    X(CO_ASSIGN, "CcCustomObject::operator=", "??4CcCustomObject@@QAEAAV0@ABV0@@Z")                                 \
    X(CO_ADD, "CcCustomObject::AddToRoom", "?AddToRoom@CcCustomObject@@QAEXPAVCcRoom@@@Z")                          \
    X(CO_DETACH, "CcCustomObject::DetachFromRoom", "?DetachFromRoom@CcCustomObject@@QAEXXZ")                        \
    X(O_CTOR, "CcObject::CcObject", "??0CcObject@@QAE@XZ")                                                          \
    X(O_COPY, "CcObject::CcObject(const&)", "??0CcObject@@QAE@ABV0@@Z")                                             \
    X(O_DTOR, "CcObject::~CcObject", "??1CcObject@@UAE@XZ")                                                         \
    X(O_ASSIGN, "CcObject::operator=", "??4CcObject@@QAEAAV0@AAV0@@Z")                                              \
    X(O_RESET, "CcObject::ResetMembers", "?ResetMembers@CcObject@@IAEXXZ")                                          \
    X(O_DETACH, "CcObject::DetachFromMesh", "?DetachFromMesh@CcObject@@IAEXXZ")                                     \
    X(O_DESTROY, "CcObject::DestroyMembers", "?DestroyMembers@CcObject@@IAEXXZ")                                    \
    X(O_SETVAMP, "CcObject::SetVampireMode", "?SetVampireMode@CcObject@@UAEXW4CC_VAMPIREMODE@@_N@Z")                \
    X(O_GETVAMP, "CcObject::GetVampireMode", "?GetVampireMode@CcObject@@QAE?AW4CC_VAMPIREMODE@@XZ")                 \
    X(O_SETPROOM, "CcObject::SetPortalRoom", "?SetPortalRoom@CcObject@@QAEXPAVCcRoom@@@Z")                          \
    X(O_SETPTYPE, "CcObject::SetPortalType", "?SetPortalType@CcObject@@QAEXW4CC_PORTALTYPE@@@Z")                    \
    X(O_GETPTYPE, "CcObject::GetPortalType", "?GetPortalType@CcObject@@QAE?AW4CC_PORTALTYPE@@XZ")                   \
    X(O_GETP, "CcObject::GetPolygon", "?GetPolygon@CcObject@@QAEPAVCcObjPolygon@@H@Z")                              \
    X(O_GETV, "CcObject::GetVertex", "?GetVertex@CcObject@@QAEPAVCcObjVertex@@H@Z")                                 \
    X(O_HIDE, "CcObject::Hide", "?Hide@CcObject@@UAEX_N@Z")                                                         \
    X(O_UNHIDE, "CcObject::Unhide", "?Unhide@CcObject@@UAEX_N@Z")                                                   \
    X(O_SETROOM, "CcObject::SetRoom", "?SetRoom@CcObject@@UAEXPAVCcRoom@@_N@Z")                                     \
    X(O_LINK, "CcObject::Link", "?Link@CcObject@@IAEXPAVCcRoom@@@Z")                                                \
    X(O_UNLINK, "CcObject::Unlink", "?Unlink@CcObject@@IAEXXZ")                                                     \
    X(O_SETMESH, "CcObject::SetMesh", "?SetMesh@CcObject@@QAEHPAVCcMesh@@@Z")                                       \
    X(O_GETMESH, "CcObject::GetMesh", "?GetMesh@CcObject@@QAEPAVCcMesh@@XZ")                                        \
    X(O_ADDR, "CcObject::AddToRoom", "?AddToRoom@CcObject@@QAEPAV1@PAVCcRoom@@@Z")                                  \
    X(O_ADDW, "CcObject::AddToWorld", "?AddToWorld@CcObject@@QAEPAV1@PAVCcWorld@@@Z")                               \
    X(O_ATTR, "CcObject::AttachToRoom", "?AttachToRoom@CcObject@@QAEXPAVCcRoom@@@Z")                                \
    X(O_ATTW, "CcObject::AttachToWorld", "?AttachToWorld@CcObject@@QAEXPAVCcWorld@@@Z")                             \
    X(O_LOADED, "CcObject::CreateLoadedEntity", "?CreateLoadedEntity@CcObject@@UAEXPAVCcLoadedScene@@H@Z")          \
    X(O_DUP, "CcObject::Duplicate", "?Duplicate@CcObject@@UAEPAVCcSrtNode@@PAV2@_NPAD@Z")                           \
    X(O_ISOBJ, "CcObject::IsObject", "?IsObject@CcObject@@UAE_NXZ")                                                 \
    X(O_SETID, "CcObject::SetObjectID", "?SetObjectID@CcObject@@UAEXI_N@Z")                                         \
    X(O_AMBIENCE, "CcObject::SetAmbience", "?SetAmbience@CcObject@@UAEXVCcColorInt@@_N@Z")                          \
    X(O_MKBSP, "CcObject::CreateDynamicBsp", "?CreateDynamicBsp@CcObject@@UAEX_N@Z")                                \
    X(O_DISBSP, "CcObject::DisableDynamicBsp", "?DisableDynamicBsp@CcObject@@UAEX_N@Z")                             \
    X(O_ENBSP, "CcObject::EnableDynamicBsp", "?EnableDynamicBsp@CcObject@@UAEX_N@Z")                                \
    X(O_GETBSP, "CcObject::GetDynamicBsp", "?GetDynamicBsp@CcObject@@QAEPAVCcBspTree@@XZ")                          \
    X(O_BOX, "CcObject::CalcBox", "?CalcBox@CcObject@@UAEXAAVCcCoord3d@@0_N@Z")                                     \
    X(O_RADIUS, "CcObject::GetCurrentRadius", "?GetCurrentRadius@CcObject@@QAEMXZ")                                 \
    X(O_BSPLIST, "CcObject::AddToBspList", "?AddToBspList@CcObject@@QAEXPAVCcBspPolyList@@@Z")
enum ObjOpId {
#define OBJ_ID(id, label, name) id,
    OBJ_OPS(OBJ_ID)
#undef OBJ_ID
        OBJ_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kObjOps[OBJ_COUNT] = {
#define OBJ_DEF(id, label, name) {label, name},
    OBJ_OPS(OBJ_DEF)
#undef OBJ_DEF
};
static const void* g_fn[2][OBJ_COUNT];

// The original's functions the scenes are built with.
enum BuildFn { B_MAT, B_MESH, B_ADDV, B_ADDP, B_BUILD, B_SETMESH, B_ATTACH, B_MKBSP, B_PARENT, B_LOADED, B_CUSTOM_ADD,
               B_POLYLIST, B_COUNT };
static const char* const kBuildFn[B_COUNT] = {
    "??0CcMaterial@@QAE@XZ",
    "??0CcMesh@@QAE@XZ",
    "?AddVertex@CcMesh@@QAEHAAVCcVertex@@@Z",
    "?AddPolygon@CcMesh@@QAEHAAVCcPolygon@@@Z",
    "?SetBuildState@CcMesh@@IAEX_N@Z",
    "?SetMesh@CcObject@@QAEHPAVCcMesh@@@Z",
    "?AttachToRoom@CcObject@@QAEXPAVCcRoom@@@Z",
    "?CreateDynamicBsp@CcObject@@UAEX_N@Z",
    "?SetParent@CcSrtNode@@QAEXPAV1@@Z",
    "?CreateLoadedEntity@CcObject@@UAEXPAVCcLoadedScene@@H@Z",
    "?AddToRoom@CcCustomObject@@QAEXPAVCcRoom@@@Z",
    "??0CcBspPolyList@@QAE@XZ",
};
static const void* g_build[B_COUNT];

static const int kVft = 15;
static const char* const kObjVft[kVft] = {
    "??_7CcObject@@6B@",        "??_7CcMesh@@6B@",       "??_7CcBlueprint@@6B@",
    "??_7CcSrtNode@@6B@",       "??_7CcNamedSrtNode@@6B@", "??_7CcCustomObject@@6BCcSrtNode@@@",
    "??_7CcCustomObject@@6BCcSortObject@@@", "??_7CcSortObject@@6B@", "??_7CcBspTree@@6B@",
    "??_7CcBspNode@@6B@",       "??_7CcBspNodePoly@@6B@", "??_7CcBspPoly@@6B@",
    "??_7CcBspPolyList@@6B@",   "??_7CcNull@@6B@",        "??_7CcObjPolygon@@6B@"};
static u32 g_vft[2][kVft];

static u32 g_cov[3];  // Duplicate with children; CreateDynamicBsp that built a tree; links freed

static int pick2(int v) {
    const bool own = (rnd() & 1) != 0;
    return (v == 1 && own) ? 1 : 0;
}
static float coord(int src) {
    if (src == 0) return (float)((int)(rnd() % 9) - 4) * 0.5f;
    const u32 r = rnd() % 100;
    if (r < 92) return uniform(-10, 10);
    if (r < 99) return uniform(-1e4, 1e4);
    return special();
}
static void call0(const void* f, void* self) { call_thiscall(f, self, nullptr, 0, nullptr); }
static u32 call1(const void* f, void* self, u32 a) { return call_thiscall(f, self, &a, 1, nullptr); }
static void call2(const void* f, void* self, u32 a, u32 b) {
    const u32 x[2] = {a, b};
    call_thiscall(f, self, x, 2, nullptr);
}

struct ObjScene {
    u32* world;
    u32* rooms[3];
    int nrooms;
    CcMaterial* mats[4];
    int nmats;
    CcMesh* meshes[3];
    int nmeshes;
    CcObject* objs[8];  // attached
    int nobjs;
    CcObject* loose[2];  // a mesh, no room
    int nloose;
    CcObject* bare;      // constructed only
    CcCustomObject* customs[3];
    int ncustoms;
    u32* lscene;
};

static CcMesh* build_mesh(ObjScene& s) {
    CcMesh* m = (CcMesh*)arena_alloc(0x144);
    call0(g_build[B_MESH], m);
    m->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    const int src = (int)(rnd() % 2);
    const int nv = 1 + (int)(rnd() % 8);
    for (int i = 0; i < nv; ++i) {
        alignas(4) static unsigned char tb[0x18];
        CcVertex& t = *(CcVertex*)tb;
        t.x = coord(src), t.y = coord(src), t.z = coord(src);
        t.next = nullptr, t.normal = nullptr, t.extra = nullptr;
        call1(g_build[B_ADDV], m, (u32)&t);
    }
    const int np = (int)(rnd() % 11);
    for (int i = 0; i < np; ++i) {
        alignas(4) static unsigned char pb[0x20];
        CcPolygon& p = *(CcPolygon*)pb;
        p.next = nullptr, p.uv = nullptr, p.paint = nullptr;
        pick_tri(nv, p.a, p.b, p.c);
        p.material = s.mats[rnd() % (u32)s.nmats];
        p.index = 0;
        call1(g_build[B_ADDP], m, (u32)&p);
    }
    const u32 r = rnd() % 6;
    if (r == 0) m->portal = true;
    else if (r == 1) m->backdrop = true;
    m->vampire = (int)(rnd() % 3);
    m->lod_enabled = (unsigned char)(rnd() & 1);
    m->visible = (unsigned char)(rnd() % 3);
    if (rnd() % 4 == 0) m->lod_max = uniform(1, 100);
    call1(g_build[B_BUILD], m, 0);
    return m;
}

static CcObject* build_object(int v, ObjScene& s, bool attach) {
    CcObject* o = (CcObject*)arena_alloc(0x16c);
    call0(g_fn[pick2(v)][O_CTOR], o);
    if (!attach && s.bare == nullptr) return o;
    call1(g_build[B_SETMESH], o, (u32)s.meshes[rnd() % (u32)s.nmeshes]);
    o->pos.x = coord(1), o->pos.y = coord(1), o->pos.z = coord(1);
    if (rnd() % 3 == 0) {
        o->rot_mode = 1;
        float* ax = (float*)o->axis_raw;
        for (int k = 0; k < 3; ++k) ax[k] = uniform(0, 6.3f);
        o->scale = uniform(0.25f, 3);
    }
    o->world_hash = 0;
    o->unknown_f0 = (rnd() % 3) == 0;
    o->is_static = (unsigned char)(rnd() & 1);
    o->object_id = rnd();
    if (!attach) return o;
    if (rnd() % 3 == 0) call1(g_build[B_MKBSP], o, 0);
    call1(g_build[B_ATTACH], o, (u32)s.rooms[rnd() % (u32)s.nrooms]);
    // links on some object polygons (the render path's lists)
    for (int i = 0; i < o->mesh->npolygons; ++i) {
        if (rnd() % 3) continue;
        char* p = (char*)o->polygons[i];
        const int nl = 1 + (int)(rnd() % 3);
        u32* prev = nullptr;
        for (int k = 0; k < nl; ++k) {
            u32* q = (u32*)arena_alloc(0x10);
            q[0] = 0, q[1] = (u32)prev;
            q[2] = (rnd() % 4) ? (u32)p : 0;
            q[3] = (u32)((int)(rnd() % 3) - 1);
            if (prev) prev[0] = (u32)q;
            else *(u32**)(p + 0x18) = q;
            prev = q;
        }
    }
    if (rnd() % 3 == 0) call2(g_build[B_LOADED], o, (u32)s.lscene, rnd() % 50);
    return o;
}

static void build_scene(int v, ObjScene& s) {
    s.world = srt_test::arena_zero(0x80);
    s.lscene = srt_test::arena_zero(0x2c);
    s.nrooms = 1 + (int)(rnd() % 3);
    for (int i = 0; i < s.nrooms; ++i) {
        s.rooms[i] = srt_test::arena_zero(0x60);
        s.rooms[i][0x2c / 4] = (u32)s.world;
    }
    s.nmats = 1 + (int)(rnd() % 4);
    for (int i = 0; i < s.nmats; ++i) {
        CcMaterial* m = (CcMaterial*)arena_alloc(0x60);
        call0(g_build[B_MAT], m);
        if (rnd() & 1) m->unknown_50 = 1;
        if (rnd() & 1) m->flag = 1;
        s.mats[i] = m;
    }
    s.nmeshes = 1 + (int)(rnd() % 3);
    for (int i = 0; i < s.nmeshes; ++i) s.meshes[i] = build_mesh(s);
    s.bare = nullptr;
    s.nobjs = 2 + (int)(rnd() % 5);
    for (int i = 0; i < s.nobjs; ++i) {
        s.objs[i] = build_object(v, s, true);
        if (i && rnd() % 2 == 0) call1(g_build[B_PARENT], s.objs[i], (u32)s.objs[rnd() % (u32)i]);
    }
    s.nloose = 1 + (int)(rnd() % 2);
    s.bare = (CcObject*)1;  // build_object: give loose objects a mesh
    for (int i = 0; i < s.nloose; ++i) s.loose[i] = build_object(v, s, false);
    s.bare = nullptr;
    s.bare = build_object(v, s, false);
    s.ncustoms = (int)(rnd() % 4);
    for (int i = 0; i < s.ncustoms; ++i) {
        CcCustomObject* c = (CcCustomObject*)arena_alloc(0x114);
        call0(g_fn[pick2(v)][CO_CTOR], c);
        c->pos.x = coord(1);
        c->sort_next = (CcSortObject*)rnd();
        c->unknown_110 = (unsigned char)rnd();
        if (rnd() % 3) call1(g_build[B_CUSTOM_ADD], c, (u32)s.rooms[rnd() % (u32)s.nrooms]);
        s.customs[i] = c;
    }
}

static int obj_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(cw);
    static ObjScene s;
    build_scene(v, s);
    auto fresh = [&](u32 size) {
        u32* p = (u32*)arena_alloc(size);
        for (u32 k = 0; k < size / 4; ++k) p[k] = rnd();
        return p;
    };
    auto any_obj = [&]() -> CcObject* {
        const u32 r = rnd() % 8;
        if (r == 0) return s.loose[rnd() % (u32)s.nloose];
        if (r == 1) return s.bare;
        return s.objs[rnd() % (u32)s.nobjs];
    };
    const bool town_op = op == O_BOX || op == O_BSPLIST || op == O_RADIUS || op == O_GETPTYPE || op == O_GETMESH ||
                         op == O_GETP || op == O_GETV;
    const bool town = town_op && g_nmesh_objs && rnd() % 3 == 0;
    CcObject* const attached = town ? (CcObject*)g_mesh_objs[rnd() % (u32)g_nmesh_objs] : s.objs[rnd() % (u32)s.nobjs];
    void* self = attached;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_float = false;
    switch (op) {
    case SO_CTOR: self = fresh(0xc), ret_val = true; break;
    case SO_COPY: case SO_ASSIGN: self = fresh(0xc), a[0] = (u32)fresh(0xc), na = 1, ret_val = true; break;
    case CO_CTOR: self = fresh(0x114), ret_val = true; break;
    case CO_COPY: case CO_ASSIGN:
        if (!s.ncustoms) s.customs[s.ncustoms++] = (CcCustomObject*)fresh(0x114);
        self = op == CO_COPY ? (void*)fresh(0x114) : (void*)s.customs[rnd() % (u32)s.ncustoms];
        a[0] = (u32)s.customs[rnd() % (u32)s.ncustoms], na = 1, ret_val = true;
        break;
    case CO_DTOR: case CO_DETACH: case CO_ADD:
        if (!s.ncustoms) {
            CcCustomObject* c = (CcCustomObject*)arena_alloc(0x114);
            call0(g_fn[0][CO_CTOR], c);
            s.customs[s.ncustoms++] = c;
        }
        self = s.customs[rnd() % (u32)s.ncustoms];
        if (op == CO_ADD) a[0] = (u32)s.rooms[rnd() % (u32)s.nrooms], na = 1;
        break;
    case O_CTOR: self = fresh(0x16c), ret_val = true; break;
    case O_COPY: self = fresh(0x16c), a[0] = (u32)any_obj(), na = 1, ret_val = true; break;
    case O_ASSIGN: self = s.bare, a[0] = (u32)any_obj(), na = 1, ret_val = true; break;
    case O_DTOR: case O_RESET: case O_DETACH: case O_DESTROY: case O_UNLINK: self = any_obj(); break;
    case O_SETVAMP: self = any_obj(), a[0] = rnd() % 4, a[1] = rnd() & 1, na = 2; break;
    case O_HIDE: case O_UNHIDE: case O_DISBSP: case O_ENBSP: self = any_obj(), a[0] = rnd() & 1, na = 1; break;
    case O_GETVAMP: case O_GETBSP: case O_ISOBJ: self = any_obj(), ret_val = true; break;
    case O_SETPROOM: self = any_obj(), a[0] = (u32)s.rooms[rnd() % (u32)s.nrooms], na = 1; break;
    case O_SETPTYPE: self = any_obj(), a[0] = rnd() % 4, na = 1; break;
    case O_GETPTYPE: case O_GETMESH: case O_RADIUS:
        if (!town && rnd() % 4 == 0) self = s.loose[0];
        ret_val = op != O_RADIUS, ret_float = op == O_RADIUS;
        break;
    case O_GETP: case O_GETV: {
        CcObject* o = town ? attached : any_obj();
        self = o;
        const int n = o->mesh ? (op == O_GETP ? o->mesh->npolygons : o->mesh->nvertices) : 3;
        a[0] = n ? rnd() % (u32)n : 0, na = 1, ret_val = true;
        break;
    }
    case O_SETROOM: {
        self = (rnd() & 1) ? (void*)s.loose[rnd() % (u32)s.nloose] : (void*)s.objs[rnd() % (u32)s.nobjs];
        const u32 r = rnd() % 5;
        a[0] = r == 0 ? 0 : r == 1 ? (u32)((CcObject*)self)->room : (u32)s.rooms[rnd() % (u32)s.nrooms];
        a[1] = rnd() & 1, na = 2;
        break;
    }
    case O_LINK: case O_ATTR: case O_ADDR:
        self = s.loose[rnd() % (u32)s.nloose], a[0] = (u32)s.rooms[rnd() % (u32)s.nrooms], na = 1;
        ret_val = op == O_ADDR;
        break;
    case O_ATTW: case O_ADDW:
        self = s.loose[rnd() % (u32)s.nloose], a[0] = (u32)s.world, na = 1, ret_val = op == O_ADDW;
        break;
    case O_SETMESH: {
        const u32 r = rnd() % 8;
        self = r == 0 ? (void*)s.loose[0] : (void*)s.bare;
        CcMesh* m = s.meshes[rnd() % (u32)s.nmeshes];
        if (r == 1) m = nullptr;
        if (r == 2) {  // one in build state
            m = (CcMesh*)arena_alloc(0x144);
            call0(g_build[B_MESH], m);
        }
        a[0] = (u32)m, na = 1, ret_val = true;
        break;
    }
    case O_LOADED: {
        u32* sc = (rnd() & 1) ? s.lscene : srt_test::arena_zero(0x2c);
        self = any_obj(), a[0] = (u32)sc, a[1] = rnd() % 50, na = 2;
        break;
    }
    case O_DUP: {
        if (rnd() & 1) {  // prefer one with children, and recursion
            for (int i = 0; i < s.nobjs; ++i)
                if (s.objs[i]->child) self = s.objs[i];
        }
        CcObject* const attached = (CcObject*)self;
        const u32 r = rnd() % 4;
        CcSrtNode* p = r == 0 ? nullptr : r == 1 ? (CcSrtNode*)s.objs[rnd() % (u32)s.nobjs] : nullptr;
        if (r == 2) p = (CcSrtNode*)s.loose[0];
        for (CcSrtNode* q = p; q; q = q->parent)  // not under itself (the original recurses forever)
            if (q == attached) p = nullptr;
        a[0] = (u32)p, a[1] = (rnd() % 4) != 0;
        a[2] = (rnd() % 3) ? 0 : (u32)arena_str((int)(rnd() % (u32)kStrPoolN));
        na = 3, ret_val = true;
        if (a[1] && attached->child) ++g_cov[0];
        break;
    }
    case O_SETID: self = any_obj(), a[0] = rnd(), a[1] = rnd() & 1, na = 2; break;
    case O_AMBIENCE: self = any_obj(), a[0] = rnd(), a[1] = rnd() & 1, na = 2; break;
    case O_MKBSP: a[0] = rnd() & 1, na = 1;
        if (rnd() % 4 == 0) self = s.bare;
        if (!((CcObject*)self)->bsp && ((CcObject*)self)->mesh) ++g_cov[1];
        break;
    case O_BOX: {
        float* b = (float*)arena_alloc(24);
        for (int k = 0; k < 6; ++k) b[k] = (rnd() % 8) ? coord(1) : special();
        a[0] = (u32)b, a[1] = (u32)(b + 3), a[2] = rnd() & 1, na = 3;
        if (town) a[2] = 0;
        break;
    }
    case O_BSPLIST: {
        void* l = arena_alloc(0xc);
        call0(g_build[B_POLYLIST], l);
        a[0] = (u32)l, na = 1;
        if (!town && rnd() % 8 == 0) self = s.bare;
        break;
    }
    default: break;
    }
    if (op == O_DETACH || op == O_DTOR || op == O_DESTROY) {
        CcObject* o = (CcObject*)self;
        bool links = false;
        if (o->polygons && o->mesh)
            for (int i = 0; i < o->mesh->npolygons; ++i) links |= *(u32*)((char*)o->polygons[i] + 0x18) != 0;
        if (links) ++g_cov[2];
    }
    set_cw(cw);
    srt_test::paint_stack();
    long double st0 = 0;
    u32 ret = call_thiscall(fn, self, a, na, ret_float ? &st0 : nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (op == O_ISOBJ) ret &= 0xff;
    if (!ret_val) ret = 0;
    g_arena_on = false;
    // vftables as tokens (our two CcSortObject vftables are folded into one);
    // the result too: GetPolygon(0) on a mesh without polygons reads past the
    // empty array into the next object, in both DLLs
    auto token = [](u32 x) {
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < kVft; ++c)
                if (x == g_vft[d][c] && x) return 0x7ff7b000u + (u32)(c == 7 ? 6 : c);
        return x;
    };
    ret = token(ret);
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    u32 st[3] = {0, 0, 0};
    memcpy(st, &st0, 10);
    out[k++] = st[0], out[k++] = st[1], out[k++] = st[2] & 0xffff;
    return k;
}

static int run_objects(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < OBJ_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kObjOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kObjOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kObjOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kObjOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int b = 0; b < B_COUNT; ++b)
        if (!(g_build[b] = GetProcAddress(orig, kBuildFn[b]))) {
            printf("%-42s missing %s\n", "CcObject", kBuildFn[b]);
            return 1;
        }
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kObjVft[c]);
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcObject");
        return 1;
    }
    load_scene(orig);
    find_mesh_objects();
    int failures = 0;
    for (int op = 0; op < OBJ_COUNT; ++op) {
        if (filter && !filter_hit(kObjOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kObjOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        u32 nonzero = 0;
        g_cov[0] = g_cov[1] = g_cov[2] = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x0b1u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = obj_run(0, g_fn[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            const u32 cov1[3] = {g_cov[0], g_cov[1], g_cov[2]};
            int nb = 0;
            guard_ours([&] { nb = obj_run(1, g_fn[1][op], op, wb, cw); });
            for (int c = 0; c < 3; ++c) g_cov[c] = cov1[c];  // count the first run only
            arena_reset();
            if (na > 5 && (wa[na - 5] || wa[na - 3] || wa[na - 2])) ++nonzero;
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++mm;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u non-zero results", sd.n, ok ? "exact" : "DIFF", "(arena)", "", nonzero);
        if (op == O_DUP) printf("; %u recursive with children", g_cov[0]);
        if (op == O_MKBSP) printf("; %u trees built", g_cov[1]);
        if (op == O_DETACH || op == O_DTOR || op == O_DESTROY) printf("; %u with polygon links", g_cov[2]);
        printf(")\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace obj_test
using obj_test::run_objects;
