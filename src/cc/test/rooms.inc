// Included by ccdiff.cpp after objects.inc. CcRoom, CcWorld and
// CcListVertex (docs/port/cc-replacement.md, "Step 4.4.5.1"), in the mesh test's
// arena.
//
// Each case builds a world with the original's functions (the same in both
// runs; the world and rooms from either DLL's constructor in our run): 1-3
// rooms with names, materials, meshes (portal meshes are flat quads),
// objects in the rooms and the world (static or not, collidable or not,
// some with a dynamic BSP), portals with portal rooms and types, nulls,
// lights, a projector, a lens flare, blueprints, material links, list
// vertices, a loaded scene, and sometimes static and portal BSPs. Then one
// function runs; the arena, the deletes, the result, ST(0) and the
// callback's calls are compared, vftables as tokens.
//
// CcWorld's constructor puts the world at the head of a global list in its
// DLL. The test finds both globals once (by constructing a world outside the
// arena) and clears them around each case, so that every world starts
// alone.

#include "../room.h"

namespace room_test {

#define ROOM_OPS(X)                                                                                                 \
    X(LV_CTOR, "CcListVertex::CcListVertex", "??0CcListVertex@@QAE@PAVCcWorld@@@Z")                                 \
    X(LV_DTOR, "CcListVertex::~CcListVertex", "??1CcListVertex@@QAE@XZ")                                            \
    X(LV_ASSIGN, "CcListVertex::operator=", "??4CcListVertex@@QAEAAV0@ABV0@@Z")                                     \
    X(LV_UNLINK, "CcListVertex::Unlink", "?Unlink@CcListVertex@@IAEXXZ")                                            \
    X(LV_GENERAL, "CcListVertex::LinktoGeneral", "?LinktoGeneral@CcListVertex@@QAEXXZ")                             \
    X(LV_TEMP, "CcListVertex::LinktoTemp", "?LinktoTemp@CcListVertex@@QAEXXZ")                                      \
    X(R_CTOR0, "CcRoom::CcRoom()", "??0CcRoom@@IAE@XZ")                                                             \
    X(R_CTOR, "CcRoom::CcRoom(CcWorld*)", "??0CcRoom@@QAE@PAVCcWorld@@@Z")                                          \
    X(R_COPY, "CcRoom::CcRoom(const&)", "??0CcRoom@@QAE@ABV0@@Z")                                                   \
    X(R_ASSIGN, "CcRoom::operator=", "??4CcRoom@@QAEAAV0@AAV0@@Z")                                                  \
    X(R_DTOR, "CcRoom::~CcRoom", "??1CcRoom@@IAE@XZ")                                                               \
    X(R_DELETE, "CcRoom::DeleteMembers", "?DeleteMembers@CcRoom@@IAEXXZ")                                           \
    X(R_RESET, "CcRoom::ResetMembers", "?ResetMembers@CcRoom@@IAEXXZ")                                              \
    X(R_SBSP, "CcRoom::GetStaticBsp", "?GetStaticBsp@CcRoom@@QAEPAVCcBspTree@@XZ")                                  \
    X(R_PBSP, "CcRoom::GetPortalBsp", "?GetPortalBsp@CcRoom@@QAEPAVCcBspTree@@XZ")                                  \
    X(R_NEXTOBJ, "CcRoom::GetNextObject", "?GetNextObject@CcRoom@@QAEPAVCcObject@@PAV2@@Z")                         \
    X(R_NEXTLIGHT, "CcRoom::GetNextLight", "?GetNextLight@CcRoom@@QAEPAVCcLight@@PAV2@@Z")                          \
    X(R_NEXTNULL, "CcRoom::GetNextNull", "?GetNextNull@CcRoom@@QAEPAVCcNull@@PAV2@@Z")                              \
    X(R_NEXTROOM, "CcRoom::GetNextRoom", "?GetNextRoom@CcRoom@@QAEPAV1@XZ")                                         \
    X(R_PREVROOM, "CcRoom::GetPrevRoom", "?GetPrevRoom@CcRoom@@QAEPAV1@XZ")                                         \
    X(R_WORLD, "CcRoom::GetWorld", "?GetWorld@CcRoom@@QAEPAVCcWorld@@XZ")                                           \
    X(R_ID, "CcRoom::GetRoomId", "?GetRoomId@CcRoom@@QAEHXZ")                                                       \
    X(R_CLEAR, "CcRoom::ClearPosFromPortals", "?ClearPosFromPortals@CcRoom@@QAEXAAVCcCoord3d@@M@Z")                 \
    X(R_TRACE, "CcRoom::TracePortals", "?TracePortals@CcRoom@@QAEPAV1@AAVCcCoord3d@@0M@Z")                          \
    X(R_MKSTATIC, "CcRoom::CreateStaticBsp", "?CreateStaticBsp@CcRoom@@UAEXPAVCcCallback@@@Z")                      \
    X(R_MKDYN, "CcRoom::CreateDynamicBsp", "?CreateDynamicBsp@CcRoom@@QAEXXZ")                                      \
    X(R_MKPORTAL, "CcRoom::CreatePortalBsp", "?CreatePortalBsp@CcRoom@@QAEXXZ")                                     \
    X(R_RMSTATIC, "CcRoom::RemoveStaticBsp", "?RemoveStaticBsp@CcRoom@@QAEXXZ")                                     \
    X(R_FREEZE, "CcRoom::Freeze", "?Freeze@CcRoom@@QAEXXZ")                                                         \
    X(W_CTOR, "CcWorld::CcWorld", "??0CcWorld@@QAE@XZ")                                                             \
    X(W_COPY, "CcWorld::CcWorld(const&)", "??0CcWorld@@QAE@ABV0@@Z")                                                \
    X(W_ASSIGN, "CcWorld::operator=", "??4CcWorld@@QAEAAV0@AAV0@@Z")                                                \
    X(W_DTOR, "CcWorld::~CcWorld", "??1CcWorld@@QAE@XZ")                                                            \
    X(W_MKROOM, "CcWorld::CreateRoom", "?CreateRoom@CcWorld@@QAEPAVCcRoom@@XZ")                                     \
    X(W_FIRST, "CcWorld::GetFirstRoom", "?GetFirstRoom@CcWorld@@QAEPAVCcRoom@@XZ")                                  \
    X(W_NEXTMAT, "CcWorld::GetNextMaterial", "?GetNextMaterial@CcWorld@@QAEPAVCcMaterial@@PAV2@@Z")                 \
    X(W_NEXTBP, "CcWorld::GetNextBlueprint", "?GetNextBlueprint@CcWorld@@QAEPAVCcBlueprint@@PAV2@@Z")               \
    X(W_BYNAME, "CcWorld::GetRoomByName", "?GetRoomByName@CcWorld@@QAEPAVCcRoom@@AAVCcName@@@Z")                    \
    X(W_BYID, "CcWorld::GetRoomById", "?GetRoomById@CcWorld@@QAEPAVCcRoom@@H@Z")                                    \
    X(W_GNULL, "CcWorld::GetNextGlobalNull", "?GetNextGlobalNull@CcWorld@@QAEPAVCcNull@@PAV2@@Z")                   \
    X(W_GOBJ, "CcWorld::GetNextGlobalObject", "?GetNextGlobalObject@CcWorld@@QAEPAVCcObject@@PAV2@@Z")              \
    X(W_NULLNAME, "CcWorld::GetNullByName", "?GetNullByName@CcWorld@@QAEPAVCcNull@@PAD0@Z")                         \
    X(W_OBJNAME, "CcWorld::GetObjectByName", "?GetObjectByName@CcWorld@@QAEPAVCcObject@@PAD0@Z")                    \
    X(W_LIGHTNAME, "CcWorld::GetLightByName", "?GetLightByName@CcWorld@@QAEPAVCcLight@@PAD0@Z")                     \
    X(W_MKSTATIC, "CcWorld::CreateStaticBsp", "?CreateStaticBsp@CcWorld@@MAEXPAVCcCallback@@@Z")                    \
    X(W_ALLSTATIC, "CcWorld::CreateAllStaticBsp", "?CreateAllStaticBsp@CcWorld@@QAEXPAVCcCallback@@@Z")             \
    X(W_ALLPORTAL, "CcWorld::CreateAllPortalBsp", "?CreateAllPortalBsp@CcWorld@@QAEXXZ")                            \
    X(W_ALLDYN, "CcWorld::CreateAllDynamicBsp", "?CreateAllDynamicBsp@CcWorld@@QAEXXZ")                             \
    X(W_RMSTATIC, "CcWorld::RemoveAllStaticBsp", "?RemoveAllStaticBsp@CcWorld@@QAEXXZ")                             \
    X(W_FREEZE, "CcWorld::FreezeAll", "?FreezeAll@CcWorld@@QAEXXZ")                                                 \
    X(W_BOX, "CcWorld::CreateBox", "?CreateBox@CcWorld@@QAEPAVCcBlueprint@@MMM@Z")                                 \
    X(O_LISTV, "CcObject::ListVertices", "?ListVertices@CcObject@@QAEXPAVCcWorld@@@Z")                              \
    X(R_LISTV, "CcRoom::ListVertices", "?ListVertices@CcRoom@@QAEXPAVCcWorld@@@Z")                                  \
    X(R_CLEARPAINT, "CcRoom::ClearPaint", "?ClearPaint@CcRoom@@QAEXXZ")                                             \
    X(W_SMOOTH, "CcWorld::SmoothAll", "?SmoothAll@CcWorld@@QAEXPAVCcCallback@@@Z")                                  \
    X(W_VPAINT, "CcWorld::VertexPaint", "?VertexPaint@CcWorld@@QAEX_NPAVCcCallback@@@Z")
enum RoomOpId {
#define ROOM_ID(id, label, name) id,
    ROOM_OPS(ROOM_ID)
#undef ROOM_ID
        ROOM_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kRoomOps[ROOM_COUNT] = {
#define ROOM_DEF(id, label, name) {label, name},
    ROOM_OPS(ROOM_DEF)
#undef ROOM_DEF
};
static const void* g_fn[2][ROOM_COUNT];

enum BuildFn { B_MAT, B_MAT_ATTACH, B_MESH, B_ADDV, B_ADDP, B_BUILD, B_OBJ, B_SETMESH, B_ATTACH, B_MKBSP,
               B_PROOM, B_PTYPE, B_NULL, B_NULL_ATTACH, B_NULL_BP, B_LIGHT, B_LIGHT_ATTACH, B_PROJ, B_PROJ_ATTACH,
               B_FLARE, B_LV, B_LV_TEMP, B_SCENE, B_LOADED, B_ALLPORTAL, B_ALLSTATIC, B_COUNT };
static const char* const kBuildFn[B_COUNT] = {
    "??0CcMaterial@@QAE@XZ",
    "?AttachToWorld@CcMaterial@@QAEXPAVCcWorld@@@Z",
    "??0CcMesh@@QAE@XZ",
    "?AddVertex@CcMesh@@QAEHAAVCcVertex@@@Z",
    "?AddPolygon@CcMesh@@QAEHAAVCcPolygon@@@Z",
    "?SetBuildState@CcMesh@@IAEX_N@Z",
    "??0CcObject@@QAE@XZ",
    "?SetMesh@CcObject@@QAEHPAVCcMesh@@@Z",
    "?AttachToRoom@CcObject@@QAEXPAVCcRoom@@@Z",
    "?CreateDynamicBsp@CcObject@@UAEX_N@Z",
    "?SetPortalRoom@CcObject@@QAEXPAVCcRoom@@@Z",
    "?SetPortalType@CcObject@@QAEXW4CC_PORTALTYPE@@@Z",
    "??0CcNull@@QAE@XZ",
    "?AttachToRoom@CcNull@@QAEHPAVCcRoom@@@Z",
    "?MakeBlueprint@CcNull@@QAEPAVCcBlueprint@@PAVCcWorld@@@Z",
    "??0CcLight@@QAE@XZ",
    "?AttachToRoom@CcLight@@QAEHPAVCcRoom@@@Z",
    "??0CcProjector@@QAE@XZ",
    "?AttachToRoom@CcProjector@@QAEXPAVCcRoom@@@Z",
    "??0CcLensFlare@@QAE@PAVCcWorld@@@Z",
    "??0CcListVertex@@QAE@PAVCcWorld@@@Z",
    "?LinktoTemp@CcListVertex@@QAEXXZ",
    "??0CcLoadedScene@@QAE@PAVCcWorld@@PAD@Z",
    "?CreateLoadedEntity@CcObject@@UAEXPAVCcLoadedScene@@H@Z",
    "?CreateAllPortalBsp@CcWorld@@QAEXXZ",
    "?CreateAllStaticBsp@CcWorld@@QAEXPAVCcCallback@@@Z",
};
static const void* g_build[B_COUNT];

static const int kVft = 16;
static const char* const kRoomVft[kVft] = {
    "??_7CcRoom@@6B@",        "??_7CcWorld@@6B@",       "??_7CcObject@@6B@",     "??_7CcMesh@@6B@",
    "??_7CcBlueprint@@6B@",   "??_7CcSrtNode@@6B@",     "??_7CcNamedSrtNode@@6B@", "??_7CcNull@@6B@",
    "??_7CcBspTree@@6B@",     "??_7CcBspNode@@6B@",     "??_7CcBspNodePoly@@6B@", "??_7CcBspPoly@@6B@",
    "??_7CcBspPolyList@@6B@", "??_7CcLight@@6B@",       "??_7CcCustomObject@@6BCcSrtNode@@@",
    "??_7CcObjPolygon@@6B@"};
static u32 g_vft[2][kVft];

// The world lists' globals of both DLLs.
static u32* g_wglob[2];

// A callback (slot 0 gets the message).
static u32 g_cb_calls, g_cb_hash;
struct FakeCallback {
    void report(float f, char* s);
};
void FakeCallback::report(float f, char* s) {
    ++g_cb_calls;
    g_cb_hash = g_cb_hash * 31 + bits_of(f);
    for (; *s; ++s) g_cb_hash = g_cb_hash * 31 + (unsigned char)*s;
}
static u32 g_cb_vft[1], g_cb_obj[1];

// Paint objects for the smooth polygons: slot 2 answers the type at +0x30
// (4 textured: rgb floats at +4, +0x14, +0x24; 3 Gouraud: colours at +4..+0xc).
struct FakePaint {
    int type();
};
int FakePaint::type() { return ((int*)this)[12]; }
static u32 g_paint_vft[3];

static u32 g_cov[2];  // ClearPosFromPortals that moved the point; TracePortals into another room

static int pick2(int v) {
    const bool own = (rnd() & 1) != 0;
    return (v == 1 && own) ? 1 : 0;
}
static float coord() {
    const u32 r = rnd() % 100;
    if (r < 60) return (float)((int)(rnd() % 9) - 4) * 0.5f;
    if (r < 98) return uniform(-6, 6);
    return special();
}
static void call0(const void* f, void* self) { call_thiscall(f, self, nullptr, 0, nullptr); }
static u32 call1(const void* f, void* self, u32 a) { return call_thiscall(f, self, &a, 1, nullptr); }
static u32 call2(const void* f, void* self, u32 a, u32 b) {
    const u32 x[2] = {a, b};
    return call_thiscall(f, self, x, 2, nullptr);
}

struct RoomScene {
    CcWorld* world;
    CcWorld* world2;  // a second, empty world (operator=)
    CcRoom* rooms[3];
    int nrooms;
    CcMaterial* mats[4];
    int nmats;
    CcMesh* meshes[4];  // meshes[0]: a portal quad
    int nmeshes;
    CcObject* objs[10];
    int nobjs;
    CcNull* nulls[4];
    int nnulls;
    CcLight* lights[3];
    int nlights;
    CcBlueprint* bps[2];
    int nbps;
    CcListVertex* lvs[4];
    int nlvs;
};
static CcRoom* any_room(RoomScene& s, bool world_too) {
    if (world_too && rnd() % 4 == 0) return s.world;
    return s.rooms[rnd() % (u32)s.nrooms];
}

static CcMesh* build_mesh(RoomScene& s, bool portal) {
    CcMesh* m = (CcMesh*)arena_alloc(0x144);
    call0(g_build[B_MESH], m);
    m->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    alignas(4) static unsigned char tb[0x18], pb[0x20];
    CcVertex& t = *(CcVertex*)tb;
    CcPolygon& p = *(CcPolygon*)pb;
    const int nv = portal ? 4 : 3 + (int)(rnd() % 5);
    for (int i = 0; i < nv; ++i) {
        if (portal) {  // a quad in z = 0, counter-clockwise
            const float h = 1 + (float)(rnd() % 4);
            t.x = (i == 1 || i == 2) ? h : -h, t.y = (i >= 2) ? h : -h, t.z = 0;
        } else {
            t.x = coord(), t.y = coord(), t.z = coord();
        }
        t.next = nullptr, t.normal = nullptr, t.extra = nullptr;
        call1(g_build[B_ADDV], m, (u32)&t);
    }
    const int np = portal ? 2 : (int)(rnd() % 8);
    for (int i = 0; i < np; ++i) {
        p.next = nullptr, p.uv = nullptr, p.paint = nullptr, p.index = 0;
        if (portal) p.a = 0, p.b = i ? 2 : 1, p.c = i ? 3 : 2;
        else pick_tri(nv, p.a, p.b, p.c);
        p.material = s.mats[rnd() % (u32)s.nmats];
        call1(g_build[B_ADDP], m, (u32)&p);
    }
    if (portal) m->portal = true;
    else if (rnd() % 6 == 0) m->backdrop = true;
    call1(g_build[B_BUILD], m, 0);
    return m;
}

static void build_scene(int v, RoomScene& s) {
    s.world = (CcWorld*)arena_alloc(0x7c);
    call0(g_fn[pick2(v)][W_CTOR], s.world);
    s.world->name().name = arena_str((rnd() % 3) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    s.world2 = nullptr;
    s.nrooms = 1 + (int)(rnd() % 3);
    for (int i = 0; i < s.nrooms; ++i) {
        s.rooms[i] = (CcRoom*)arena_alloc(0x50);
        call1(g_fn[pick2(v)][R_CTOR], s.rooms[i], (u32)s.world);
        s.rooms[i]->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    }
    s.nmats = 1 + (int)(rnd() % 3);
    for (int i = 0; i < s.nmats; ++i) {
        CcMaterial* m = (CcMaterial*)arena_alloc(0x60);
        call0(g_build[B_MAT], m);
        if (rnd() & 1) m->unknown_50 = 1;
        if (rnd() & 1) m->flag = 1;
        call1(g_build[B_MAT_ATTACH], m, (u32)s.world);
        s.mats[i] = m;
    }
    s.nmeshes = 2 + (int)(rnd() % 3);
    for (int i = 0; i < s.nmeshes; ++i) s.meshes[i] = build_mesh(s, i == 0);
    s.nobjs = 2 + (int)(rnd() % 8);
    for (int i = 0; i < s.nobjs; ++i) {
        CcObject* o = (CcObject*)arena_alloc(0x16c);
        call0(g_build[B_OBJ], o);
        const bool portal = rnd() % 3 == 0;
        call1(g_build[B_SETMESH], o, (u32)s.meshes[portal ? 0 : 1 + rnd() % (u32)(s.nmeshes - 1)]);
        o->pos.x = coord(), o->pos.y = coord(), o->pos.z = coord();
        if (!portal && rnd() % 3 == 0) {  // portals keep the identity rotation (tests aim along z)
            o->rot_mode = 1;
            float* ax = (float*)o->axis_raw;
            for (int k = 0; k < 3; ++k) ax[k] = uniform(0, 6.3f);
            o->scale = uniform(0.5f, 2);
        }
        o->world_hash = 0;
        o->is_static = (rnd() % 3) != 0 || portal;
        o->collidable = (rnd() % 4) != 0 || portal;
        o->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
        if (rnd() % 4 == 0) call1(g_build[B_MKBSP], o, 0);
        CcRoom* home = any_room(s, !portal);
        if (portal) {
            // a portal of room k leads to a later room (no cycles: the trace would never end)
            const int k = (int)(rnd() % (u32)s.nrooms);
            home = s.rooms[k];
            CcRoom* to = k + 1 < s.nrooms ? s.rooms[k + 1 + rnd() % (u32)(s.nrooms - k - 1)] : nullptr;
            call1(g_build[B_PROOM], o, (u32)to);
            call1(g_build[B_PTYPE], o, (rnd() % 4) ? 0 : 1);
        }
        call1(g_build[B_ATTACH], o, (u32)home);
        s.objs[i] = o;
    }
    s.nnulls = (int)(rnd() % 4);
    for (int i = 0; i < s.nnulls; ++i) {
        CcNull* n = (CcNull*)arena_alloc(0x118);
        call0(g_build[B_NULL], n);
        n->name().name = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
        call1(g_build[B_NULL_ATTACH], n, (u32)any_room(s, true));
        s.nulls[i] = n;
    }
    s.nbps = (int)(rnd() % 3);
    for (int i = 0; i < s.nbps; ++i) {
        CcNull* n = (CcNull*)arena_alloc(0x118);
        call0(g_build[B_NULL], n);
        s.bps[i] = (CcBlueprint*)call1(g_build[B_NULL_BP], n, (u32)s.world);
    }
    s.nlights = (int)(rnd() % 3);
    for (int i = 0; i < s.nlights; ++i) {
        CcLight* l = (CcLight*)arena_alloc(0x178);
        call0(g_build[B_LIGHT], l);
        *(char**)((char*)l + 0xf8) = arena_str((rnd() % 4) ? (int)(rnd() % (u32)kStrPoolN) : -1);
        call1(g_build[B_LIGHT_ATTACH], l, (u32)any_room(s, true));
        s.lights[i] = l;
    }
    if (rnd() % 3 == 0) {
        void* p = arena_alloc(200);
        call0(g_build[B_PROJ], p);
        call1(g_build[B_PROJ_ATTACH], p, (u32)any_room(s, true));
    }
    if (rnd() % 3 == 0) call1(g_build[B_FLARE], arena_alloc(0x18), (u32)s.world);
    for (int i = 0, n = (int)(rnd() % 3); i < n; ++i) {  // sprite templates
        u32* node = srt_test::arena_zero(0x10);
        CcMaterial* m = (CcMaterial*)arena_alloc(0x60);
        call0(g_build[B_MAT], m);
        node[3] = (u32)m;
        node[2] = (u32)s.world;
        node[0] = (u32)s.world->sprite_templates;
        if (node[0]) ((u32*)node[0])[1] = (u32)node;
        s.world->sprite_templates = (CcSpriteTemplate*)node;
    }
    s.nlvs = (int)(rnd() % 4);
    for (int i = 0; i < s.nlvs; ++i) {
        CcListVertex* lv = (CcListVertex*)arena_alloc(0x20);
        call1(g_build[B_LV], lv, (u32)s.world);
        lv->x = coord();
        if (rnd() % 3 == 0) call0(g_build[B_LV_TEMP], lv);
        s.lvs[i] = lv;
    }
    if (rnd() % 3 == 0) {
        void* sc = arena_alloc(0x2c);
        call2(g_build[B_SCENE], sc, (u32)s.world, (u32)arena_str((int)(rnd() % (u32)kStrPoolN)));
        for (int i = 0; i < s.nobjs; ++i)
            if (rnd() % 3 == 0) call2(g_build[B_LOADED], s.objs[i], (u32)sc, rnd() % 20);
    }
    // paints on the polygons of smooth (+0x50) materials, as the lights leave them
    for (int i = 0; i < s.nmeshes; ++i) {
        CcMesh* m = s.meshes[i];
        for (int j = 0; j < m->npolygons; ++j) {
            CcPolygon* p = ((CcPolygon**)m->poly_end)[j];
            if (!p->material->unknown_50) continue;
            u32* q = (u32*)arena_alloc(0x34);
            q[0] = (u32)g_paint_vft;
            const u32 r = rnd() % 8;
            q[12] = r < 4 ? 4 : r < 7 ? 3 : 1;
            for (int k = 1; k < 12; ++k) {
                const float f = (rnd() % 16) ? uniform(0, 1) : special();
                q[k] = q[12] == 4 ? bits_of(f) : rnd() & ((rnd() % 4) ? 0xffffffu : 0xffffffffu);
            }
            p->paint = q;
        }
    }
    if (rnd() % 2) call0(g_build[B_ALLPORTAL], s.world);
    if (rnd() % 3 == 0) call1(g_build[B_ALLSTATIC], s.world, 0);
}

static u32 g_room_saved[2], g_room_saved_prev[2];
static bool g_room_active;  // a case is running: its world lists are saved
// The world lists as they were before the case (also after a crash in it).
static void room_restore() {
    g_arena_on = false;
    if (!g_room_active) return;
    g_room_active = false;
    for (int d = 0; d < 2; ++d) {
        *g_wglob[d] = g_room_saved[d];
        if (g_room_saved[d]) ((u32*)g_room_saved[d])[0x54 / 4] = g_room_saved_prev[d];
    }
}
static int room_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    // every world starts alone
    u32* const saved = g_room_saved;
    u32* const saved_prev = g_room_saved_prev;
    for (int d = 0; d < 2; ++d) {
        saved[d] = *g_wglob[d];
        saved_prev[d] = saved[d] ? ((u32*)saved[d])[0x54 / 4] : 0;
        *g_wglob[d] = 0;
    }
    g_room_active = true;
    arena_reset();
    g_arena_on = true;
    set_cw(cw);
    {
        int (FakePaint::*t)() = &FakePaint::type;
        memcpy(&g_paint_vft[2], &t, 4);
    }
    srt_test::paint_stack();  // the setup copies stack bytes (padding) too
    static RoomScene s;
    build_scene(v, s);
    // the scene's world heads both DLLs' lists (it came from either constructor)
    *g_wglob[0] = *g_wglob[1] = (u32)s.world;
    auto fresh = [&](u32 size) {
        u32* p = (u32*)arena_alloc(size);
        for (u32 k = 0; k < size / 4; ++k) p[k] = rnd();
        return p;
    };
    auto pool = [&]() -> u32 { return (rnd() % 5) ? (u32)kStrPool[rnd() % (u32)kStrPoolN] : 0; };
    {
        void (FakeCallback::*f)(float, char*) = &FakeCallback::report;
        memcpy(&g_cb_vft[0], &f, 4);
        g_cb_obj[0] = (u32)g_cb_vft;
        int (FakePaint::*t)() = &FakePaint::type;
        memcpy(&g_paint_vft[2], &t, 4);
    }
    g_cb_calls = g_cb_hash = 0;
    const u32 cb = (rnd() % 3 == 0) ? (u32)g_cb_obj : 0;
    CcRoom* const room = any_room(s, true);
    void* self = room;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false;
    float* point = nullptr;
    switch (op) {
    case LV_CTOR: self = fresh(0x20), a[0] = (u32)s.world, na = 1; break;
    case LV_ASSIGN: self = fresh(0x20), a[0] = (u32)fresh(0x20), na = 1, ret_val = true; break;
    case LV_DTOR: case LV_UNLINK: case LV_GENERAL: case LV_TEMP:
        if (!s.nlvs) {
            s.lvs[s.nlvs] = (CcListVertex*)arena_alloc(0x20);
            call1(g_build[B_LV], s.lvs[s.nlvs++], (u32)s.world);
        }
        self = s.lvs[rnd() % (u32)s.nlvs];
        break;
    case R_CTOR0: self = fresh(0x50), ret_val = true; break;
    case R_CTOR: self = fresh(0x50), a[0] = (u32)s.world, na = 1, ret_val = true; break;
    case R_COPY: self = fresh(0x50), a[0] = (u32)room, na = 1, ret_val = true; break;
    case R_ASSIGN: self = s.rooms[rnd() % (u32)s.nrooms], a[0] = (u32)room, na = 1, ret_val = true; break;
    case R_DTOR: case R_DELETE: case R_RESET: case R_MKDYN: case R_MKPORTAL: case R_RMSTATIC: case R_FREEZE: break;
    case R_SBSP: case R_PBSP: case R_NEXTROOM: case R_PREVROOM: case R_WORLD: case R_ID: ret_val = true; break;
    case R_NEXTOBJ: {
        CcObject* o = (rnd() % 3) ? nullptr : s.objs[rnd() % (u32)s.nobjs];
        a[0] = (u32)o, na = 1, ret_val = true;
        break;
    }
    case R_NEXTLIGHT: a[0] = (s.nlights && rnd() % 2) ? (u32)s.lights[rnd() % (u32)s.nlights] : 0, na = 1, ret_val = true; break;
    case R_NEXTNULL: a[0] = (s.nnulls && rnd() % 2) ? (u32)s.nulls[rnd() % (u32)s.nnulls] : 0, na = 1, ret_val = true; break;
    case R_CLEAR: {
        point = (float*)arena_alloc(12);
        // near a portal of the room (just behind its plane), or any object
        CcObject* o = (CcObject*)room->list[3];
        if (!o || rnd() % 4 == 0) o = s.objs[rnd() % (u32)s.nobjs];
        for (int k = 0; k < 3; ++k) point[k] = (&o->pos.x)[k] + uniform(-1.5f, 1.5f);
        point[2] = o->pos.z - uniform(0, 1.2f);
        if (rnd() % 10 == 0) point[rnd() % 3] = special();
        a[0] = (u32)point, a[1] = bits_of((rnd() % 8) ? uniform(0, 2) : special()), na = 2;
        break;
    }
    case R_TRACE: {
        float* f = (float*)arena_alloc(24);
        for (int k = 0; k < 6; ++k) f[k] = coord() * 2;
        call0(g_build[B_ALLPORTAL], s.world);
        for (int i = 0; i < s.nrooms; ++i)
            if (s.rooms[i]->list[3] && rnd() % 4) self = s.rooms[i];
        if (CcObject* o = (CcObject*)((CcRoom*)self)->list[3]) {  // through a portal of the room, along z
            if (rnd() % 4) {
                const float dx = uniform(-1, 1), dy = uniform(-1, 1);
                f[0] = f[3] = o->pos.x + dx, f[1] = f[4] = o->pos.y + dy;
                f[2] = o->pos.z - uniform(0.1f, 2), f[5] = o->pos.z + uniform(0.1f, 2);
            }
        }
        a[0] = (u32)f, a[1] = (u32)(f + 3), a[2] = bits_of(uniform(0, 1)), na = 3, ret_val = true;
        break;
    }
    case R_MKSTATIC: a[0] = cb, na = 1; break;
    case W_CTOR: self = fresh(0x7c), ret_val = true; break;
    case W_COPY: self = fresh(0x7c), a[0] = (u32)s.world, na = 1, ret_val = true; break;
    case W_ASSIGN:
        s.world2 = (CcWorld*)arena_alloc(0x7c);
        call0(g_fn[0][W_CTOR], s.world2);
        *g_wglob[0] = *g_wglob[1] = (u32)s.world2;
        self = s.world2, a[0] = (u32)s.world, na = 1, ret_val = true;
        break;
    case W_DTOR: case W_ALLPORTAL: case W_ALLDYN: case W_RMSTATIC: case W_FREEZE: self = s.world; break;
    case W_MKROOM: case W_FIRST: self = s.world, ret_val = true; break;
    case W_NEXTMAT: self = s.world, a[0] = (rnd() % 2) ? (u32)s.mats[rnd() % (u32)s.nmats] : 0, na = 1, ret_val = true; break;
    case W_NEXTBP: self = s.world, a[0] = (s.nbps && rnd() % 2) ? (u32)s.bps[rnd() % (u32)s.nbps] : 0, na = 1, ret_val = true; break;
    case W_BYNAME: {
        u32* n = srt_test::arena_zero(8);
        const u32 r = rnd() % 4;
        if (r == 0) n[0] = (u32)arena_str((int)(rnd() % (u32)kStrPoolN));
        else if (r == 1) {
            CcRoom* rr = s.rooms[rnd() % (u32)s.nrooms];
            if (rr->name().name) n[0] = (u32)hook_strdup(rr->name().name);
        }
        else if (r == 2 && s.world->name().name) n[0] = (u32)hook_strdup(s.world->name().name);
        self = s.world, a[0] = (u32)n, na = 1, ret_val = true;
        break;
    }
    case W_BYID: self = s.world, a[0] = rnd() % 5, na = 1, ret_val = true; break;
    case W_GNULL: self = s.world, a[0] = (s.nnulls && rnd() % 2) ? (u32)s.nulls[rnd() % (u32)s.nnulls] : 0, na = 1, ret_val = true; break;
    case W_GOBJ: self = s.world, a[0] = (rnd() % 2) ? (u32)s.objs[rnd() % (u32)s.nobjs] : 0, na = 1, ret_val = true; break;
    case W_NULLNAME: case W_OBJNAME: case W_LIGHTNAME: {
        self = s.world, a[0] = pool(), a[1] = pool(), na = 2, ret_val = true;
        if (!a[0]) a[0] = (u32)kStrPool[1];
        char* existing = nullptr;  // half the time a name that exists
        if (op == W_NULLNAME && s.nnulls) existing = s.nulls[rnd() % (u32)s.nnulls]->name().name;
        if (op == W_OBJNAME) existing = s.objs[rnd() % (u32)s.nobjs]->name().name;
        if (op == W_LIGHTNAME && s.nlights) existing = *(char**)((char*)s.lights[rnd() % (u32)s.nlights] + 0xf8);
        if (existing && (rnd() & 1)) a[0] = (u32)existing, a[1] = (rnd() % 3) ? 0 : a[1];
        break;
    }
    case W_MKSTATIC: case W_ALLSTATIC: self = s.world, a[0] = cb, na = 1; break;
    case O_LISTV: self = s.objs[rnd() % (u32)s.nobjs], a[0] = (u32)s.world, na = 1; break;
    case R_LISTV: a[0] = (u32)s.world, na = 1; break;
    case R_CLEARPAINT: break;
    case W_SMOOTH: self = s.world, a[0] = cb, na = 1; break;
    case W_VPAINT: self = s.world, a[0] = rnd() & 1, a[1] = cb, na = 2; break;
    case W_BOX:
        self = s.world, na = 3, ret_val = true;
        for (int k = 0; k < 3; ++k) a[k] = bits_of((rnd() % 10) ? uniform(0.1f, 8) : special());
        break;
    default: break;
    }
    auto paint_hash = [&]() {  // the fake paints' colours
        u32 h = 0;
        for (int i = 0; i < s.nmeshes; ++i)
            for (int j = 0; j < s.meshes[i]->npolygons; ++j) {
                const u32* q = (const u32*)((CcPolygon**)s.meshes[i]->poly_end)[j]->paint;
                if (q && q[0] == (u32)g_paint_vft)
                    for (int k = 1; k < 12; ++k) h = h * 31 + q[k];
            }
        return h;
    };
    const u32 paints_before = op == W_SMOOTH ? paint_hash() : 0;
    auto phash = [&]() { return point ? bits_of(point[0]) ^ bits_of(point[1]) * 3 ^ bits_of(point[2]) * 7 : 0u; };
    const u32 before = phash();
    set_cw(cw);
    srt_test::paint_stack();
    u32 ret = call_thiscall(fn, self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (!ret_val) ret = 0;
    g_arena_on = false;
    if (v == 0 && point && phash() != before) ++g_cov[0];
    if (v == 0 && op == R_TRACE && ret) ++g_cov[1];
    if (v == 0 && op == W_SMOOTH && paint_hash() != paints_before) ++g_cov[1];
    auto token = [](u32 x) {
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < kVft; ++c)
                if (x == g_vft[d][c] && x) return 0x7ff7a000u + (u32)c;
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
    out[k++] = g_cb_calls;
    out[k++] = g_cb_hash;
    room_restore();
    return k;
}

// The global list head: the dword of the DLL's image that points at a world
// just constructed outside the arena. The world is then taken out again.
static u32* find_world_global(void* dll, const void* ctor) {
    alignas(16) static unsigned char dummy[2][0x80];
    static int n;
    unsigned char* w = dummy[n++ & 1];
    call0(ctor, w);
    // the writable sections of the image
    const unsigned char* base = (const unsigned char*)dll;
    const u32 pe = *(const u32*)(base + 0x3c);
    const unsigned nsec = *(const unsigned short*)(base + pe + 6);
    const unsigned optsz = *(const unsigned short*)(base + pe + 0x14);
    u32* found = nullptr;
    for (unsigned i = 0; i < nsec && !found; ++i) {
        const unsigned char* sh = base + pe + 0x18 + optsz + 40 * i;
        const u32 vsize = *(const u32*)(sh + 8), va = *(const u32*)(sh + 12), flags = *(const u32*)(sh + 36);
        if (!(flags & 0x80000000u)) continue;
        for (u32 off = 0; off + 4 <= vsize; off += 4)
            if (*(const u32*)(base + va + off) == (u32)w) {
                found = (u32*)(base + va + off);
                break;
            }
    }
    if (found) {
        const u32 next = ((u32*)w)[0x50 / 4];
        *found = next;
        if (next) ((u32*)next)[0x54 / 4] = 0;
    }
    return found;
}

static int run_rooms(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < ROOM_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kRoomOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kRoomOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kRoomOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kRoomOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int b = 0; b < B_COUNT; ++b)
        if (!(g_build[b] = GetProcAddress(orig, kBuildFn[b]))) {
            printf("%-42s missing %s\n", "CcRoom", kBuildFn[b]);
            return 1;
        }
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < kVft; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kRoomVft[c]);
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours)) {
        printf("%-42s imports not found: skipped\n", "CcRoom");
        return 1;
    }
    if (!g_wglob[0]) g_wglob[0] = find_world_global(orig, g_fn[0][W_CTOR]);
    if (!g_wglob[1]) g_wglob[1] = find_world_global(ours, g_fn[1][W_CTOR]);
    if (!g_wglob[0] || !g_wglob[1]) {
        printf("%-42s world list not found: skipped\n", "CcWorld");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < ROOM_COUNT; ++op) {
        if (filter && !filter_hit(kRoomOps[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kRoomOps[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        u32 nonzero = 0, cbs = 0;
        g_cov[0] = g_cov[1] = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 17], wb[1 << 17];
            const u64 seed = 0x400du ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = room_run(0, g_fn[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = room_run(1, g_fn[1][op], op, wb, cw); });
            arena_reset();
            if (na > 4 && wa[na - 4]) ++nonzero;
            if (na > 2 && wa[na - 2]) ++cbs;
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
        if (cbs) printf("; %u with callbacks", cbs);
        if (op == R_CLEAR) printf("; %u points moved", g_cov[0]);
        if (op == R_TRACE) printf("; %u into another room", g_cov[1]);
        if (op == W_SMOOTH) printf("; %u changed colours", g_cov[1]);
        printf(")\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace room_test
using room_test::run_rooms;
