// Included by ccdiff.cpp after streams.inc. CcPosition, CcOrientation,
// CcPosNode, CcSrtNode, CcNamedSrtNode and CcNull (docs/port/cc-replacement.md,
// "Step 4.3") and CcLight ("Step 4.5.5.2": its scenes hold lights too, and
// its paint tests run on objects in the town), in the mesh test's arena (operator new / delete, _strdup and
// free of both DLLs redirected there).
//
// Each run builds a random hierarchy of up to 12 nodes in the arena: each
// node built by the original's constructor or, in our DLL's run, randomly by
// ours or the original's (the game mixes them: the original's loader makes
// its nodes, our functions then work on them through the original's
// vftables, and the reverse). Then it gives the nodes random transforms
// (rotation modes 0-2), names, rooms (fake ones, with their lists of nulls),
// user data, blueprints (the original's), loaded entities, brings some world
// transforms up to date with the original's GetWorldRelation and makes others
// stale, and calls the function under test on one of them. Compared: the
// whole used arena (vftables as tokens), the deletes and frees in order and
// the result. The stack below the caller is filled with a pattern first:
// CcNull::Clone copies uninitialised stack words into the new null.
//
// The portal traces (CcPosition::SetPosAndTracePortals,
// CcSrtNode::TraceRoomFromRoot) run in the town's real rooms (line.inc),
// with points inside the rooms' bounding boxes.

#include "../light.h"
#include "../srtnode.h"

namespace srt_test {  // its op names clash with the other tests'

enum SrtOpKind { K_POS, K_ORI, K_PN, K_SRT, K_NAMED, K_NULL, K_LIGHT };
struct SrtOpDef {
    const char* label;
    const char* name;
    int kind;  // which class "this" is
};
enum SrtOp {
    P_CTOR, P_ASSIGN, P_ASSIGN_COORD, P_TRACE,
    O_CTOR, O_ASSIGN, O_ASSIGN_COORD, O_ASSIGN_ROT, O_ASSIGN_POS, O_ASSIGN_ROOM,
    PN_CTOR, PN_DTOR, PN_ASSIGN, PN_NOTIFY, PN_SETPARENT, PN_WORLD, PN_NODEREL, PN_RETNODEREL,
    S_CTOR, S_COPY, S_DTOR, S_ASSIGN, S_SETROOM, S_HIDE, S_UNHIDE, S_CREATEBSP, S_ENABLEBSP, S_DISABLEBSP,
    S_CREATELOADED, S_DUPLICATE, S_CALCBOX_HALF, S_CALCBOX, S_ISOBJECT, S_ISNULL, S_ISLIGHT, S_VAMPIRE, S_OBJECTID,
    S_AMBIENCE, S_NOTIFY, S_HASH, S_WORLD, S_NODEREL, S_SETPARENT, S_DELETEH, S_TRACE, S_SETMAT, S_SETAXIS,
    S_SETQUAT, S_GETROT, S_GETROOM, S_NEWPARENT, S_LINK, S_UNLINKH, S_UNLINKP, S_UNLINKC,
    N_CTOR, N_COPY, N_DTOR, N_ASSIGN, N_GETBP, N_BYNAME, N_CLEARNAMES,
    U_CTOR, U_COPY, U_DTOR, U_ASSIGN, U_SETROOM, U_HIDE, U_UNHIDE, U_CREATELOADED, U_DUPLICATE, U_ISNULL, U_GETBP,
    U_ADDTOROOM, U_ATTACH, U_MAKEBP, U_CLONE, U_RESET, U_DETACH,
    L_CTOR, L_COPY, L_DTOR, L_ASSIGN, L_SETROOM, L_HIDE, L_UNHIDE, L_CREATELOADED, L_DUPLICATE, L_ISLIGHT, L_GETBP,
    L_ATTEN, L_ADDTOROOM, L_ATTACH, L_SETLIGHTMAP, L_MAKEBP, L_CLONE, L_CAMREL, L_LITPOINT, L_PAINTROOM, L_PAINTOBJ,
    L_RESET, L_DETACH,
    SRT_COUNT
};
static const SrtOpDef kSrtOps[SRT_COUNT] = {
    {"CcPosition::CcPosition", "??0CcPosition@@QAE@XZ", K_POS},
    {"CcPosition::operator=", "??4CcPosition@@QAEAAV0@ABV0@@Z", K_POS},
    {"CcPosition::operator=(CcCoord3d&)", "??4CcPosition@@QAEAAVCcCoord3d@@AAV1@@Z", K_POS},
    {"CcPosition::SetPosAndTracePortals", "?SetPosAndTracePortals@CcPosition@@QAE_NAAVCcCoord3d@@M@Z", K_POS},
    {"CcOrientation::CcOrientation", "??0CcOrientation@@QAE@XZ", K_ORI},
    {"CcOrientation::operator=", "??4CcOrientation@@QAEAAV0@AAV0@@Z", K_ORI},
    {"CcOrientation::operator=(CcCoord3d&)", "??4CcOrientation@@QAEAAVCcCoord3d@@AAV1@@Z", K_ORI},
    {"CcOrientation::operator=(CcMatrixRot&)", "??4CcOrientation@@QAEAAVCcMatrixRot@@AAV1@@Z", K_ORI},
    {"CcOrientation::operator=(CcPosition&)", "??4CcOrientation@@QAEAAVCcPosition@@AAV1@@Z", K_ORI},
    {"CcOrientation::operator=(CcRoom*)", "??4CcOrientation@@QAEPAVCcRoom@@PAV1@@Z", K_ORI},
    {"CcPosNode::CcPosNode", "??0CcPosNode@@QAE@XZ", K_PN},
    {"CcPosNode::~CcPosNode", "??1CcPosNode@@QAE@XZ", K_PN},
    {"CcPosNode::operator=", "??4CcPosNode@@QAEAAV0@ABV0@@Z", K_PN},
    {"CcPosNode::NotifyChange", "?NotifyChange@CcPosNode@@QAEXXZ", K_PN},
    {"CcPosNode::SetParent", "?SetParent@CcPosNode@@QAEXPAVCcSrtNode@@@Z", K_PN},
    {"CcPosNode::GetWorldRelation", "?GetWorldRelation@CcPosNode@@QAEXXZ", K_PN},
    {"CcPosNode::GetNodeRelation", "?GetNodeRelation@CcPosNode@@QAEXPAVCcSrtNode@@@Z", K_PN},
    {"CcPosNode::RetNodeRelation", "?RetNodeRelation@CcPosNode@@QAE?AVCcCoord3d@@PAVCcSrtNode@@AAV2@@Z", K_PN},
    {"CcSrtNode::CcSrtNode", "??0CcSrtNode@@QAE@XZ", K_SRT},
    {"CcSrtNode::CcSrtNode(const&)", "??0CcSrtNode@@QAE@ABV0@@Z", K_SRT},
    {"CcSrtNode::~CcSrtNode", "??1CcSrtNode@@UAE@XZ", K_SRT},
    {"CcSrtNode::operator=", "??4CcSrtNode@@QAEAAV0@ABV0@@Z", K_SRT},
    {"CcSrtNode::SetRoom", "?SetRoom@CcSrtNode@@UAEXPAVCcRoom@@_N@Z", K_SRT},
    {"CcSrtNode::Hide", "?Hide@CcSrtNode@@UAEX_N@Z", K_SRT},
    {"CcSrtNode::Unhide", "?Unhide@CcSrtNode@@UAEX_N@Z", K_SRT},
    {"CcSrtNode::CreateDynamicBsp", "?CreateDynamicBsp@CcSrtNode@@UAEX_N@Z", K_SRT},
    {"CcSrtNode::EnableDynamicBsp", "?EnableDynamicBsp@CcSrtNode@@UAEX_N@Z", K_SRT},
    {"CcSrtNode::DisableDynamicBsp", "?DisableDynamicBsp@CcSrtNode@@UAEX_N@Z", K_SRT},
    {"CcSrtNode::CreateLoadedEntity", "?CreateLoadedEntity@CcSrtNode@@UAEXPAVCcLoadedScene@@H@Z", K_SRT},
    {"CcSrtNode::Duplicate", "?Duplicate@CcSrtNode@@UAEPAV1@PAV1@_NPAD@Z", K_SRT},
    {"CcSrtNode::CalcBox(half)", "?CalcBox@CcSrtNode@@UAEXAAVCcCoord3d@@_N@Z", K_SRT},
    {"CcSrtNode::CalcBox(max, min)", "?CalcBox@CcSrtNode@@UAEXAAVCcCoord3d@@0_N@Z", K_SRT},
    {"CcSrtNode::IsObject", "?IsObject@CcSrtNode@@UAE_NXZ", K_SRT},
    {"CcSrtNode::IsNull", "?IsNull@CcSrtNode@@UAE_NXZ", K_SRT},
    {"CcSrtNode::IsLight", "?IsLight@CcSrtNode@@UAE_NXZ", K_SRT},
    {"CcSrtNode::SetVampireMode", "?SetVampireMode@CcSrtNode@@UAEXW4CC_VAMPIREMODE@@_N@Z", K_SRT},
    {"CcSrtNode::SetObjectID", "?SetObjectID@CcSrtNode@@UAEXI_N@Z", K_SRT},
    {"CcSrtNode::SetAmbience", "?SetAmbience@CcSrtNode@@UAEXVCcColorInt@@_N@Z", K_SRT},
    {"CcSrtNode::NotifyChange", "?NotifyChange@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::CalcHashValue", "?CalcHashValue@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::GetWorldRelation", "?GetWorldRelation@CcSrtNode@@QAE_NXZ", K_SRT},
    {"CcSrtNode::GetNodeRelation", "?GetNodeRelation@CcSrtNode@@QAE_NPAV1@@Z", K_SRT},
    {"CcSrtNode::SetParent", "?SetParent@CcSrtNode@@QAEXPAV1@@Z", K_SRT},
    {"CcSrtNode::DeleteHierarchy", "?DeleteHierarchy@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::TraceRoomFromRoot", "?TraceRoomFromRoot@CcSrtNode@@QAEPAVCcRoom@@XZ", K_SRT},
    {"CcSrtNode::SetMatrixRotation", "?SetMatrixRotation@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::SetAxisRotation", "?SetAxisRotation@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::SetQuatRotation", "?SetQuatRotation@CcSrtNode@@QAEXXZ", K_SRT},
    {"CcSrtNode::GetRotation", "?GetRotation@CcSrtNode@@QAEXAAVCcMatrixRot@@@Z", K_SRT},
    {"CcSrtNode::GetRoom", "?GetRoom@CcSrtNode@@QAEPAVCcRoom@@XZ", K_SRT},
    {"CcSrtNode::NewParent", "?NewParent@CcSrtNode@@MAEXPAV1@@Z", K_SRT},
    {"CcSrtNode::LinkAsChildOf", "?LinkAsChildOf@CcSrtNode@@IAEXPAV1@@Z", K_SRT},
    {"CcSrtNode::UnlinkFromHierarchy", "?UnlinkFromHierarchy@CcSrtNode@@IAEXXZ", K_SRT},
    {"CcSrtNode::UnlinkFromParent", "?UnlinkFromParent@CcSrtNode@@IAEXXZ", K_SRT},
    {"CcSrtNode::UnlinkFromChildren", "?UnlinkFromChildren@CcSrtNode@@IAEXXZ", K_SRT},
    {"CcNamedSrtNode::CcNamedSrtNode", "??0CcNamedSrtNode@@QAE@XZ", K_NAMED},
    {"CcNamedSrtNode::CcNamedSrtNode(const&)", "??0CcNamedSrtNode@@QAE@ABV0@@Z", K_NAMED},
    {"CcNamedSrtNode::~CcNamedSrtNode", "??1CcNamedSrtNode@@UAE@XZ", K_NAMED},
    {"CcNamedSrtNode::operator=", "??4CcNamedSrtNode@@QAEAAV0@AAV0@@Z", K_NAMED},
    {"CcNamedSrtNode::GetBlueprint", "?GetBlueprint@CcNamedSrtNode@@UAEPAVCcBlueprint@@XZ", K_NAMED},
    {"CcNamedSrtNode::GetByName", "?GetByName@CcNamedSrtNode@@QAEPAV1@PAD@Z", K_NAMED},
    {"CcNamedSrtNode::ClearNames", "?ClearNames@CcNamedSrtNode@@QAEXXZ", K_NAMED},
    {"CcNull::CcNull", "??0CcNull@@QAE@XZ", K_NULL},
    {"CcNull::CcNull(const&)", "??0CcNull@@QAE@ABV0@@Z", K_NULL},
    {"CcNull::~CcNull", "??1CcNull@@UAE@XZ", K_NULL},
    {"CcNull::operator=", "??4CcNull@@QAEAAV0@AAV0@@Z", K_NULL},
    {"CcNull::SetRoom", "?SetRoom@CcNull@@UAEXPAVCcRoom@@_N@Z", K_NULL},
    {"CcNull::Hide", "?Hide@CcNull@@UAEX_N@Z", K_NULL},
    {"CcNull::Unhide", "?Unhide@CcNull@@UAEX_N@Z", K_NULL},
    {"CcNull::CreateLoadedEntity", "?CreateLoadedEntity@CcNull@@UAEXPAVCcLoadedScene@@H@Z", K_NULL},
    {"CcNull::Duplicate", "?Duplicate@CcNull@@UAEPAVCcSrtNode@@PAV2@_NPAD@Z", K_NULL},
    {"CcNull::IsNull", "?IsNull@CcNull@@UAE_NXZ", K_NULL},
    {"CcNull::GetBlueprint", "?GetBlueprint@CcNull@@UAEPAVCcBlueprint@@XZ", K_NULL},
    {"CcNull::AddToRoom", "?AddToRoom@CcNull@@QAEPAV1@PAVCcRoom@@@Z", K_NULL},
    {"CcNull::AttachToRoom", "?AttachToRoom@CcNull@@QAEHPAVCcRoom@@@Z", K_NULL},
    {"CcNull::MakeBlueprint", "?MakeBlueprint@CcNull@@QAEPAVCcBlueprint@@PAVCcWorld@@@Z", K_NULL},
    {"CcNull::Clone", "?Clone@CcNull@@QAEPAV1@PAVCcRoom@@@Z", K_NULL},
    {"CcNull::ResetMembers", "?ResetMembers@CcNull@@IAEXXZ", K_NULL},
    {"CcNull::DetachFromRoom", "?DetachFromRoom@CcNull@@IAEXXZ", K_NULL},
    {"CcLight::CcLight", "??0CcLight@@QAE@XZ", K_LIGHT},
    {"CcLight::CcLight(const&)", "??0CcLight@@QAE@ABV0@@Z", K_LIGHT},
    {"CcLight::~CcLight", "??1CcLight@@UAE@XZ", K_LIGHT},
    {"CcLight::operator=", "??4CcLight@@QAEAAV0@AAV0@@Z", K_LIGHT},
    {"CcLight::SetRoom", "?SetRoom@CcLight@@UAEXPAVCcRoom@@_N@Z", K_LIGHT},
    {"CcLight::Hide", "?Hide@CcLight@@UAEX_N@Z", K_LIGHT},
    {"CcLight::Unhide", "?Unhide@CcLight@@UAEX_N@Z", K_LIGHT},
    {"CcLight::CreateLoadedEntity", "?CreateLoadedEntity@CcLight@@UAEXPAVCcLoadedScene@@H@Z", K_LIGHT},
    {"CcLight::Duplicate", "?Duplicate@CcLight@@UAEPAVCcSrtNode@@PAV2@_NPAD@Z", K_LIGHT},
    {"CcLight::IsLight", "?IsLight@CcLight@@UAE_NXZ", K_LIGHT},
    {"CcLight::GetBlueprint", "?GetBlueprint@CcLight@@UAEPAVCcBlueprint@@XZ", K_LIGHT},
    {"CcLight::GetAttenuationAtDist", "?GetAttenuationAtDist@CcLight@@UAEMM@Z", K_LIGHT},
    {"CcLight::AddToRoom", "?AddToRoom@CcLight@@QAEPAV1@PAVCcRoom@@@Z", K_LIGHT},
    {"CcLight::AttachToRoom", "?AttachToRoom@CcLight@@QAEHPAVCcRoom@@@Z", K_LIGHT},
    {"CcLight::SetLightMap", "?SetLightMap@CcLight@@QAEXPAVGtTexture@@@Z", K_LIGHT},
    {"CcLight::MakeBlueprint", "?MakeBlueprint@CcLight@@QAEPAVCcBlueprint@@PAVCcWorld@@@Z", K_LIGHT},
    {"CcLight::Clone", "?Clone@CcLight@@QAEPAV1@PAVCcRoom@@@Z", K_LIGHT},
    {"CcLight::GetCameraRelation", "?GetCameraRelation@CcLight@@IAEXPAVCcCamera@@@Z", K_LIGHT},
    {"CcLight::LitPoint", "?LitPoint@CcLight@@IAEXAAVCcCoord3d@@0AAVCcColorFlt@@@Z", K_LIGHT},
    {"CcLight::PaintRoom", "?PaintRoom@CcLight@@QAEXPAVCcRoom@@_N@Z", K_LIGHT},
    {"CcLight::PaintObject", "?PaintObject@CcLight@@IAEXPAVCcObject@@_N@Z", K_LIGHT},
    {"CcLight::ResetMembers", "?ResetMembers@CcLight@@IAEXXZ", K_LIGHT},
    {"CcLight::DetachFromRoom", "?DetachFromRoom@CcLight@@IAEXXZ", K_LIGHT},
};

// ---- the scene -------------------------------------------------------------------

// The light tests (step 4.5.5.2) add lights to the scene; the other tests
// draw only the first three classes.
enum { NC_SRT, NC_NAMED, NC_NULL, NC_LIGHT, NC_COUNT };
static const u32 kNodeSize[NC_COUNT] = {0xf8, 0x100, 0x118, 0x178};
static const char* const kNodeCtor[NC_COUNT] = {"??0CcSrtNode@@QAE@XZ", "??0CcNamedSrtNode@@QAE@XZ", "??0CcNull@@QAE@XZ",
                                                "??0CcLight@@QAE@XZ"};
static const char* const kNodeVft[NC_COUNT] = {"??_7CcSrtNode@@6B@", "??_7CcNamedSrtNode@@6B@", "??_7CcNull@@6B@",
                                               "??_7CcLight@@6B@"};
static const void* g_node_ctor[2][NC_COUNT];
static u32 g_node_vft[2][NC_COUNT];
static bool g_lights;
static u32 g_cov_painted, g_cov_hits;  // PaintObject: polygons painted, light-to-object rays that hit (the original's PhLine)
static const void* g_orig_line_ctor;
static const void* g_orig_line_bsp;                         // this op's scene has lights
static const void* g_light_blueprint_ctor;    // the original's CcBlueprint(CcLight*, CcWorld*)
static const void* g_light_set_light_map;     // the original's CcLight::SetLightMap
static u32 g_paint_vft[2][3];                 // CcPolyPaintFlat, CcPolyPaintTri, CcPolyPaintTriF (orig, ours)
static const void* g_paint_ctor[3];           // the original's Flat(CcColorInt&), Tri(CcColorInt& x3), TriF(CcColorFltA& x3)
static u32 g_bp_vft[2];  // CcBlueprint (the blueprints Duplicate and MakeBlueprint make)
static const void* g_blueprint_ctor;     // the original's CcBlueprint(CcNull*, CcWorld*)
static const void* g_orig_world_rel;     // the original's CcSrtNode::GetWorldRelation
static const int kMaxSrtNodes = 12;

struct SrtScene {
    u32* world;     // fake CcWorld: blueprint list at +0x5c
    u32* rooms[3];  // fake CcRooms: list of nulls at +0x1c, world at +0x2c
    u32* loaded;    // fake CcLoadedScene: list of loaded entities at +0x1c
    CcSrtNode* node[kMaxSrtNodes + 1];  // + the target, when no node has its class
    int cls[kMaxSrtNodes + 1];
    int n;
    bool real_rooms;
};

static u32* arena_zero(u32 n) {
    u32* p = (u32*)arena_alloc(n);
    memset(p, 0, n);
    return p;
}
static float srt_float() {
    const u32 r = rnd() % 100;
    if (r < 85) return uniform(-8, 8);
    if (r < 97) return uniform(-1000, 1000);
    return special();
}
static bool in_subtree(CcSrtNode* root, CcSrtNode* n) {
    for (; n; n = n->parent)
        if (n == root) return true;
    return false;
}
static void link_child(CcSrtNode* c, CcSrtNode* p) {
    c->parent = p;
    c->prev = nullptr;
    c->next = p->child;
    if (p->child) p->child->prev = c;
    p->child = c;
}
static void attach_light(CcLight* l, CcRoom* r) {
    l->room = r;
    l->room_prev = nullptr;
    CcLight*& head = *(CcLight**)((char*)r + 0x30);
    l->room_next = head;
    if (head) head->room_prev = l;
    head = l;
}
static void attach_null(CcNull* u, CcRoom* r) {
    u->room = r;
    u->room_prev = nullptr;
    CcNull*& head = *(CcNull**)((char*)r + 0x1c);
    u->room_next = head;
    if (head) head->room_prev = u;
    head = u;
}
// A point inside one of the town's rooms (line.inc), and that room.
static CcRoom* town_point(float* p) {
    const SceneRoom& r = g_rooms[rnd() % (u32)g_nrooms];
    for (int k = 0; k < 3; ++k) p[k] = r.lo[k] <= r.hi[k] ? uniform(r.lo[k], r.hi[k]) : 0.0f;
    return r.room;
}

// A stand-in for the game's objects' CalcBox(max, min) (vftable slot 9): the
// node's world position plus or minus its scale (as an extent), then the
// children. Some plain nodes of the CalcBox tests get a copy of the
// original's CcSrtNode vftable with this in slot 9.
static u32 g_box_vft[18];
struct BoxNode {
    void calc(CcCoord3d& mx, CcCoord3d& mn, bool rec);
};
void BoxNode::calc(CcCoord3d& mx, CcCoord3d& mn, bool rec) {
    CcSrtNode* t = (CcSrtNode*)this;
    const float e = t->scale < 0 ? -t->scale : t->scale;
    const float p[3] = {t->world.t.x, t->world.t.y, t->world.t.z};
    float* hi = &mx.x;
    float* lo = &mn.x;
    for (int k = 0; k < 3; ++k) {
        if (p[k] + e > hi[k]) hi[k] = p[k] + e;
        if (p[k] - e < lo[k]) lo[k] = p[k] - e;
    }
    if (!rec) return;
    typedef void(__thiscall * Box)(CcSrtNode*, CcCoord3d&, CcCoord3d&, bool);
    for (CcSrtNode* c = t->child; c; c = c->next) (*(Box*)(*(u32*)c + 9 * 4))(c, mx, mn, rec);
}

static void paint_stack();
static u32 g_tex_ptr[3] = {0x7a001000u, 0x7a002000u, 0x7a003000u};  // light maps (never read)
static float unit_f(u32 odds) { return rnd() % odds == 0 ? special() : uniform(0, 1); }
// A light's own fields, its room (list +0x30), light map (and so the
// original's "LightMap" material), blueprint and loaded entity.
static void init_light(SrtScene& s, CcLight* l) {
    l->color = {unit_f(40), unit_f(40), unit_f(40)};
    l->intensity = rnd() % 8 ? uniform(0, 2) : special();
    l->outer = rnd() % 4 ? uniform(1, 60) : __builtin_bit_cast(float, 0x7f7fffffu);
    l->inner = rnd() % 6 ? uniform(0, 30) : special();
    l->inv_range = rnd() % 8 ? uniform(0, 2) : special();
    l->inv_cone = uniform(0, 3);
    l->baked = (unsigned char)(rnd() % 3), l->enabled = (unsigned char)(rnd() % 3);
    l->unknown_14e = (unsigned char)rnd(), l->shadows = (unsigned char)(rnd() % 3);
    l->flare = (CcLensFlare*)(rnd() & 1 ? 0 : 0x7b000000u | (rnd() & 0xfff0));
    l->star_size = srt_float(), l->star_intensity = srt_float(), l->star_dir_size = srt_float();
    l->flare_intensity = srt_float();
    l->dir = {uniform(-1, 1), uniform(-1, 1), uniform(-1, 1)};
    l->cone_inner = rnd() & 1 ? 3.14159274f : uniform(0, 3.5);
    l->cone_outer = rnd() & 1 ? 3.14159274f : uniform(0, 3.5);
    l->cam_dir = {srt_float(), srt_float(), srt_float()};
    l->unknown_124 = (int)rnd(), l->unknown_128 = (int)rnd();
    if (rnd() % 4) attach_light(l, (CcRoom*)s.rooms[rnd() % 3]);
    if (rnd() % 3 == 0) {
        const u32 t = g_tex_ptr[rnd() % 3];
        paint_stack();  // the material copies a stack material's padding
        call_thiscall(g_light_set_light_map, l, &t, 1, nullptr);  // with a room: the material too
    }
    if (rnd() % 8 == 0) {
        const u32 a[2] = {(u32)l, (u32)s.world};
        l->blueprint = (CcBlueprint*)call_thiscall(g_light_blueprint_ctor, arena_alloc(0x20), a, 2, nullptr);
    }
    if (rnd() % 6 == 0) {  // a loaded entity at the head of the scene's list of lights
        u32* e = arena_zero(0x18);
        u32& head = s.loaded[0x20 / 4];
        e[1] = (u32)&s.loaded[0x20 / 4];
        e[2] = (u32)&l->entity;
        e[3] = (u32)l->name_raw;
        e[4] = rnd();
        e[5] = head;
        if (head) ((u32*)head)[0] = (u32)e;
        head = (u32)e;
        l->entity = e;
    }
}

// Builds the scene; v: 0 the original's run (all its constructors), 1 ours.
static void srt_build(SrtScene& s, int v, bool real_rooms, int min_class, bool box) {
    s.real_rooms = real_rooms;
    s.world = arena_zero(0x80);
    for (u32*& r : s.rooms) {
        r = arena_zero(0x40);
        r[0x2c / 4] = (u32)s.world;
    }
    s.loaded = arena_zero(0x40);
    s.n = 1 + (int)(rnd() % kMaxSrtNodes);
    for (int i = 0; i < s.n; ++i) {
        int c = (int)(rnd() % (g_lights ? 4 : 3));
        if (c < min_class) c = min_class;
        const bool own = (rnd() & 1) != 0;  // drawn in both runs
        const int d = (v == 1 && own) ? 1 : 0;
        void* p = arena_alloc(kNodeSize[c]);
        call_thiscall(g_node_ctor[d][c], p, nullptr, 0, nullptr);
        s.node[i] = (CcSrtNode*)p;
        s.cls[i] = c;
    }
    // hierarchy: parents come first
    for (int i = 1; i < s.n; ++i)
        if (rnd() % 4) link_child(s.node[i], s.node[rnd() % (u32)i]);
    for (int i = 0; i < s.n; ++i) {
        CcSrtNode* t = s.node[i];
        if (real_rooms) {  // identity rotations, world positions in rooms
            t->rot_mode = 0;
            for (int k = 0; k < 9; ++k) t->rot.m[k] = (k % 4) ? 0.0f : 1.0f;
            t->rot.scale = t->rot.inv_scale2 = 1.0f;
            float w[3];
            CcRoom* room = town_point(w);
            if (t->parent) {
                const CcCoord3d& pw = t->parent->world.t;
                t->pos.x = w[0] - pw.x, t->pos.y = w[1] - pw.y, t->pos.z = w[2] - pw.z;
            } else {
                t->pos.x = w[0], t->pos.y = w[1], t->pos.z = w[2];
            }
            t->room = (rnd() % 8) ? room : nullptr;
            t->world_hash = 0;
            call_thiscall(g_orig_world_rel, t, nullptr, 0, nullptr);
            continue;
        }
        t->pos.x = srt_float(), t->pos.y = srt_float(), t->pos.z = srt_float();
        t->rot_mode = (int)(rnd() % 3);
        for (float& m : t->rot.m) m = (rnd() % 16) ? uniform(-1, 1) : special();
        t->rot.scale = uniform(0.25, 4);
        t->rot.inv_scale2 = 1.0f / (t->rot.scale * t->rot.scale);
        t->scale = (rnd() % 16) ? uniform(0.25, 4) : special();
        t->axis().x = uniform(-4, 4), t->axis().y = uniform(-4, 4), t->axis().z = uniform(-4, 4);
        t->axis().order = (int)(rnd() % 2);
        for (float& q : t->quat.q) q = uniform(-1, 1);
        t->unknown_f0 = (rnd() & 1) != 0;
        if (s.cls[i] < NC_NULL) t->room = (rnd() & 1) ? (CcRoom*)s.rooms[rnd() % 3] : nullptr;
        if (s.cls[i] != NC_SRT) {
            CcName& nm = ((CcNamedSrtNode*)t)->name();
            nm.name = arena_str((rnd() % 6) ? (int)(rnd() % (u32)kStrPoolN) : -1);
            nm.prefix = arena_str((rnd() % 3) ? (int)(rnd() % (u32)kStrPoolN) : -1);
        }
        if (s.cls[i] == NC_LIGHT) init_light(s, (CcLight*)t);
        if (s.cls[i] == NC_NULL) {
            CcNull* u = (CcNull*)t;
            if (rnd() % 4) attach_null(u, (CcRoom*)s.rooms[rnd() % 3]);
            if (rnd() % 3 == 0) {
                u->user_size = 1 + rnd() % 13;
                u->user_data = arena_alloc(u->user_size);
                for (u32 k = 0; k < u->user_size; ++k) ((unsigned char*)u->user_data)[k] = (unsigned char)rnd();
            }
            if (rnd() % 8 == 0) {
                const u32 a[2] = {(u32)u, (u32)s.world};
                u->blueprint = (CcBlueprint*)call_thiscall(g_blueprint_ctor, arena_alloc(0x20), a, 2, nullptr);
            }
            if (rnd() % 6 == 0) {  // a loaded entity at the head of the scene's list
                u32* e = arena_zero(0x18);
                u32& head = s.loaded[0x1c / 4];
                e[1] = (u32)&s.loaded[0x1c / 4];
                e[2] = (u32)&u->entity;
                e[3] = (u32)((CcNamedSrtNode*)u)->name_raw;
                e[4] = rnd();
                e[5] = head;
                if (head) ((u32*)head)[0] = (u32)e;
                head = (u32)e;
                u->entity = e;
            }
        }
    }
    if (real_rooms) return;
    if (box)
        for (int i = 0; i < s.n; ++i)
            if (s.cls[i] == NC_SRT && (rnd() & 1)) *(u32*)s.node[i] = (u32)g_box_vft;
    // world transforms: some up to date (the original's code), some stale
    for (int i = 0; i < s.n; ++i)
        if (rnd() % 4) call_thiscall(g_orig_world_rel, s.node[i], nullptr, 0, nullptr);
    for (int i = 0; i < s.n; ++i) {
        CcSrtNode* t = s.node[i];
        const u32 r = rnd() % 8;
        if (r == 0) t->world_hash = 0;
        else if (r == 1) t->parent_hash = (int)rnd();
        const u32 q = rnd() % 4;
        t->rel_hash = q == 0 ? 0 : q == 1 ? s.node[rnd() % (u32)s.n]->world_hash : t->rel_hash;
    }
}

// PaintObject's and PaintRoom's light: the original's constructor, no
// parent, its world transform current (identity rotation, in the town), in a
// town room (the shadow rays go through its world's BSP), its relative
// transform PaintRoom's copy of the world one (or not).
static CcLight* paint_light() {
    u32* p = (u32*)arena_alloc(kNodeSize[NC_LIGHT]);
    call_thiscall(g_node_ctor[0][NC_LIGHT], p, nullptr, 0, nullptr);
    CcLight* l = (CcLight*)p;
    // The shadow rays go through the light's room's world (+0x2c); the
    // town's CcWorld has no BSP of its own, so a fake room names a town room
    // with one, and the light sits inside it.
    const SceneRoom& rm = g_rooms[g_room_with_nodes[rnd() % (u32)g_nrwn]];
    CcCoord3d c;
    point_in(rm, 0, c);
    const float w[3] = {c.x, c.y, c.z};
    u32* r = arena_zero(0x40);
    r[0x2c / 4] = (u32)rm.room;
    l->world_hash = (int)(rnd() | 1);
    for (int k = 0; k < 9; ++k) l->world.m[k] = (k % 4) ? 0.0f : 1.0f;
    l->world.scale = l->world.inv_scale2 = 1.0f;
    l->world.t = {w[0], w[1], w[2]};
    memcpy((void*)&l->relative, &l->world, sizeof l->world);
    if (rnd() % 6 == 0) l->relative.t = {w[0] + uniform(-5, 5), w[1], w[2]};
    l->room = (CcRoom*)r;
    l->color = {unit_f(40), unit_f(40), unit_f(40)};
    l->intensity = rnd() % 10 ? uniform(0.1, 1) : special();
    l->outer = rnd() % 5 ? uniform(5, 60) : __builtin_bit_cast(float, 0x7f7fffffu);
    l->inner = rnd() % 8 ? uniform(0, 20) : special();
    l->inv_range = 1.0f / (l->outer - l->inner);
    if (rnd() % 10 == 0) l->inv_range = special();
    l->enabled = rnd() % 8 ? 1 : 0;
    l->baked = rnd() % 6 ? 1 : 0;
    l->shadows = rnd() % 4 ? 1 : 0;
    if (rnd() % 20 == 0) l->shadows = 2, l->enabled = 2, l->baked = 2;  // whole bytes
    l->cone_outer = rnd() & 1 ? 3.14159274f : uniform(0.5, 3);
    l->cone_inner = uniform(0, 1);
    return l;
}
// An object (CcObject fields by offset) near the light: a mesh of up to 12
// vertices (some with normals) and polygons, three materials (flat or not,
// paint kinds 0-3), the polygons' old paints (the original's) or none.
static u32* paint_object(CcLight* l) {
    u32* o = arena_zero(0x170);
    unsigned char* b = (unsigned char*)o;
    o[0x1c / 4] = rnd() | 1;
    float* w = (float*)(o + 0x58 / 4);
    const float sc = rnd() % 3 ? 1.0f : uniform(0.5, 2);
    gen_rotation(w, sc);
    w[9] = sc, w[10] = 1.0f / (sc * sc);
    for (int k = 0; k < 3; ++k) w[11 + k] = (&l->world.t.x)[k] + uniform(-25, 25);
    b[0x166] = rnd() % 6 ? 1 : (rnd() & 1 ? 0 : 2);
    if (rnd() % 12 == 0) return o;  // no mesh
    const int nv = 3 + (int)(rnd() % 10), np = (int)(rnd() % 10);
    u32* mesh = arena_zero(0x130);
    mesh[0x10c / 4] = (u32)nv, mesh[0x118 / 4] = (u32)np;
    u32* va = (u32*)arena_alloc(4 * nv);
    u32* ova = (u32*)arena_alloc(4 * nv);
    for (int i = 0; i < nv; ++i) {
        u32* v = arena_zero(0x18);
        for (int k = 0; k < 3; ++k) ((float*)v)[k] = rnd() % 100 ? uniform(-5, 5) : special();
        if (rnd() & 1) {
            float* nn = (float*)arena_alloc(12);
            for (int k = 0; k < 3; ++k) nn[k] = uniform(-1, 1);
            v[4] = (u32)nn;
        }
        va[i] = (u32)v;
        u32* ov = (u32*)arena_alloc(0x1c);
        for (int k = 0; k < 7; ++k) ov[k] = rnd();
        ova[i] = (u32)ov;
    }
    mesh[0x128 / 4] = (u32)va;
    o[0x13c / 4] = (u32)ova;
    u32* mats[3];
    for (u32*& m : mats) {
        m = arena_zero(0x60);
        ((unsigned char*)m)[0] = (unsigned char)(rnd() % 3);
        const u32 k = rnd() % 10;
        m[0x50 / 4] = k == 0 ? 0 : k == 1 ? 3 : 1 + (k & 1);
        for (int j = 0; j < 7; ++j) ((float*)m)[0x34 / 4 + j] = rnd() % 4 ? unit_f(40) : uniform(0, 1.3);
    }
    u32* pa = (u32*)arena_alloc(4 * (np ? np : 1));
    for (int i = 0; i < np; ++i) {
        u32* q = arena_zero(0x20);
        for (int k = 0; k < 3; ++k) q[2 + k] = rnd() % nv;
        q[5] = (u32)mats[rnd() % 3];
        const u32 kind = rnd() % 4;
        if (kind) {  // an old paint, by the original's constructors
            u32 col[12];
            for (int k = 0; k < 12; ++k) col[k] = kind == 3 ? bits_of(unit_f(30)) : rnd();
            u32* c = (u32*)arena_alloc(48);
            memcpy(c, col, 48);
            const u32 args[3] = {(u32)c, (u32)(c + 4), (u32)(c + 8)};
            void* paint = arena_alloc(kind == 1 ? 8 : kind == 2 ? 0x10 : 0x34);
            call_thiscall(g_paint_ctor[kind - 1], paint, args, kind == 1 ? 1 : 3, nullptr);
            q[6] = (u32)paint;
        }
        pa[i] = (u32)q;
    }
    mesh[0x124 / 4] = (u32)pa;
    o[0x118 / 4] = (u32)mesh;
    return o;
}

// A node of a class at least c (named: named or null), or -1.
static int pick_node(const SrtScene& s, int c) {
    int idx[kMaxSrtNodes + 1], k = 0;
    for (int i = 0; i < s.n; ++i)
        if (s.cls[i] >= c) idx[k++] = i;
    return k ? idx[rnd() % (u32)k] : -1;
}
// A node outside t's subtree (or 0, or t itself, when allowed).
static CcSrtNode* pick_outside(const SrtScene& s, CcSrtNode* t, bool allow_self) {
    const u32 r = rnd() % 8;
    if (r == 0) return nullptr;
    if (r == 1 && allow_self) return t;
    for (int tries = 0; tries < 8; ++tries) {
        CcSrtNode* p = s.node[rnd() % (u32)s.n];
        if (!in_subtree(t, p)) return p;
    }
    return nullptr;
}

// Fills the stack below the caller with a pattern (no __chkstk without a CRT:
// under 4 KB).
__attribute__((noinline)) static void paint_stack() {
    volatile unsigned char buf[3800];
    for (unsigned i = 0; i < sizeof buf; ++i) buf[i] = 0xcd;
}

static u32 g_srt_rets;  // non-zero results, for the report

static int srt_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    const int kind = kSrtOps[op].kind;
    const bool trace = op == P_TRACE || op == S_TRACE;
    const bool dup = op == U_DUPLICATE || op == L_DUPLICATE;
    static SrtScene s;
    g_lights = kind == K_LIGHT;
    set_cw(cw);
    // GetByName and ClearNames take every child for a named node; Duplicate
    // needs a room on every null (its world gets the blueprints)
    const int min_class = (op == N_BYNAME || op == N_CLEARNAMES) ? NC_NAMED : NC_SRT;
    srt_build(s, v, trace, min_class, op == S_CALCBOX_HALF || op == S_CALCBOX);
    if (dup)  // the copies' blueprints need the rooms' world
        for (int i = 0; i < s.n; ++i) {
            if (s.cls[i] == NC_NULL && !s.node[i]->room) attach_null((CcNull*)s.node[i], (CcRoom*)s.rooms[rnd() % 3]);
            else if (s.cls[i] == NC_LIGHT && !s.node[i]->room) attach_light((CcLight*)s.node[i], (CcRoom*)s.rooms[rnd() % 3]);
        }
    u32* const scratch = (u32*)arena_alloc(0x40);  // results, matrices, boxes
    for (int k = 0; k < 16; ++k) scratch[k] = bits_of(srt_float());
    CcRoom* const fake_room = (CcRoom*)s.rooms[rnd() % 3];
    void* self = nullptr;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_bool = false, ret_ptr = false;
    if (kind == K_POS || kind == K_ORI) {
        u32* o = (u32*)arena_alloc(0x3c);
        for (int k = 0; k < 15; ++k) o[k] = bits_of(srt_float());
        o[3] = (rnd() & 1) ? (u32)fake_room : 0;
        u32* b = (u32*)arena_alloc(0x3c);
        for (int k = 0; k < 15; ++k) b[k] = bits_of(srt_float());
        self = o;
        if (op == P_TRACE) {
            CcRoom* r = town_point((float*)o);
            o[3] = (rnd() % 8) ? (u32)r : 0;
            town_point((float*)b);
            if (rnd() % 8 == 0) memcpy(b, o, 12);  // zero length
            a[0] = (u32)b, a[1] = bits_of(srt_float()), na = 2, ret_bool = true;
        } else if (op == O_ASSIGN_ROOM) {
            a[0] = (u32)fake_room, na = 1, ret_ptr = true;
        } else if (op != P_CTOR && op != O_CTOR) {
            a[0] = (u32)b, na = 1, ret_ptr = true;
        } else {
            ret_ptr = true;
        }
    } else if (kind == K_PN) {
        CcPosNode* pn = (CcPosNode*)arena_alloc(0x24);
        u32* w = (u32*)pn;
        for (int k = 0; k < 9; ++k) w[k] = bits_of(srt_float());
        pn->node = (rnd() % 4) ? s.node[rnd() % (u32)s.n] : nullptr;
        const u32 r = rnd() % 4;
        CcSrtNode* other = s.node[rnd() % (u32)s.n];
        pn->rel_hash = r == 0 ? 0 : r == 1 ? other->world_hash : (int)rnd();
        pn->parent_hash = (pn->node && (rnd() & 1)) ? pn->node->world_hash : (rnd() & 1) ? 0 : (int)rnd();
        self = pn;
        switch (op) {
        case PN_ASSIGN: {
            u32* b = (u32*)arena_alloc(0x24);
            for (int k = 0; k < 9; ++k) b[k] = rnd();
            a[0] = (u32)b, na = 1, ret_ptr = true;
            break;
        }
        case PN_SETPARENT: a[0] = (rnd() % 4) ? (u32)s.node[rnd() % (u32)s.n] : 0, na = 1; break;
        case PN_NODEREL: a[0] = (u32)other, na = 1; break;
        case PN_RETNODEREL: a[0] = (u32)scratch, a[1] = (u32)other, a[2] = (u32)(scratch + 4), na = 3, ret_ptr = true; break;
        case PN_CTOR: ret_ptr = true; break;
        default: break;
        }
    } else {
        const int c = kind == K_SRT ? NC_SRT : kind == K_NAMED ? NC_NAMED : kind == K_NULL ? NC_NULL : NC_LIGHT;
        int ti = pick_node(s, c);
        if (ti < 0) {  // no node of that class: make one (the original's)
            void* p = arena_alloc(kNodeSize[c]);
            call_thiscall(g_node_ctor[0][c], p, nullptr, 0, nullptr);
            s.node[s.n] = (CcSrtNode*)p, s.cls[s.n] = c, ti = s.n++;
        }
        CcSrtNode* t = s.node[ti];
        self = t;
        const bool rec = (rnd() % 4) != 0;
        switch (op) {
        case S_CTOR:
        case N_CTOR:
        case U_CTOR:
        case L_CTOR: {
            u32* p = (u32*)arena_alloc(kNodeSize[c]);
            for (u32 k = 0; k < kNodeSize[c] / 4; ++k) p[k] = rnd();
            self = p, ret_ptr = true;
            break;
        }
        case S_COPY:
        case N_COPY:
        case U_COPY:
        case L_COPY: {
            u32* p = (u32*)arena_alloc(kNodeSize[c]);
            for (u32 k = 0; k < kNodeSize[c] / 4; ++k) p[k] = rnd();
            self = p, a[0] = (u32)t, na = 1, ret_ptr = true;
            break;
        }
        case S_ASSIGN:
        case N_ASSIGN:
        case U_ASSIGN:
        case L_ASSIGN: a[0] = (u32)s.node[pick_node(s, c)], na = 1, ret_ptr = true; break;
        case S_SETROOM:
        case U_SETROOM:
        case L_SETROOM: a[0] = (rnd() % 4) ? (u32)fake_room : 0, a[1] = rec, na = 2; break;
        case S_HIDE: case S_UNHIDE: case S_CREATEBSP: case S_ENABLEBSP: case S_DISABLEBSP:
        case U_HIDE: case U_UNHIDE: a[0] = rec, na = 1; break;
        case L_HIDE: case L_UNHIDE: a[0] = rnd() % 8 ? rec : 2 + (rnd() & 0x100), na = 1; break;  // the whole byte
        case S_CREATELOADED:
        case U_CREATELOADED:
        case L_CREATELOADED: a[0] = (u32)s.loaded, a[1] = rnd(), na = 2; break;
        case S_DUPLICATE: a[0] = (u32)s.node[rnd() % (u32)s.n], a[1] = rec, a[2] = 0, na = 3, ret_ptr = true; break;
        case U_DUPLICATE:
        case L_DUPLICATE: {
            if (!t->room) {
                if (op == U_DUPLICATE) attach_null((CcNull*)t, fake_room);
                else attach_light((CcLight*)t, fake_room);
            }
            static char suffix[8];
            const int si = (int)(rnd() % 4);
            const char* sv = si == 0 ? "_dup" : si == 1 ? "2" : "";
            for (int k = 0; (suffix[k] = sv[k]) != 0; ++k) {}
            a[0] = (u32)pick_outside(s, t, !rec), a[1] = rec, a[2] = si == 3 ? 0 : (u32)suffix, na = 3, ret_ptr = true;
            break;
        }
        case S_CALCBOX_HALF: a[0] = (u32)scratch, a[1] = rec, na = 2; break;
        case S_CALCBOX: a[0] = (u32)scratch, a[1] = (u32)(scratch + 3), a[2] = rec, na = 3; break;
        case S_ISOBJECT: case S_ISNULL: case S_ISLIGHT: case U_ISNULL: case L_ISLIGHT: ret_bool = true; break;
        case S_VAMPIRE: case S_OBJECTID: case S_AMBIENCE: a[0] = rnd(), a[1] = rec, na = 2; break;
        case S_WORLD: ret_bool = true; break;
        case S_NODEREL: a[0] = (u32)s.node[rnd() % (u32)s.n], na = 1, ret_bool = true; break;
        case S_SETPARENT:
        case S_LINK: a[0] = (u32)pick_outside(s, t, true), na = 1; break;
        case S_NEWPARENT: a[0] = (u32)s.node[rnd() % (u32)s.n], na = 1; break;
        case S_TRACE:
        case S_GETROOM:
        case N_GETBP:
        case U_GETBP:
        case L_GETBP: ret_ptr = true; break;
        case S_GETROT: a[0] = (u32)scratch, na = 1; break;
        case N_BYNAME: {
            const int j = pick_node(s, NC_NAMED);
            const char* nm = ((CcNamedSrtNode*)s.node[j])->name().name;
            char* q = (rnd() % 3 && nm) ? (char*)hook_strdup(nm) : arena_str((int)(rnd() % (u32)kStrPoolN));
            a[0] = (u32)q, na = 1, ret_ptr = true;
            break;
        }
        case U_ADDTOROOM:
        case U_CLONE:
        case L_ADDTOROOM:
        case L_CLONE: a[0] = (u32)fake_room, na = 1, ret_ptr = true; break;
        case U_ATTACH:
        case L_ATTACH: a[0] = (u32)fake_room, na = 1, ret_bool = true; break;
        case U_MAKEBP:
        case L_MAKEBP: a[0] = (u32)s.world, na = 1, ret_ptr = true; break;
        case L_SETLIGHTMAP: a[0] = rnd() % 4 ? g_tex_ptr[rnd() % 3] : 0, na = 1; break;
        case L_CAMREL: a[0] = (u32)s.node[rnd() % (u32)s.n], na = 1; break;  // any node as the camera
        case L_ATTEN: {
            CcLight* l = (CcLight*)t;
            const float d = rnd() % 8 ? uniform(0, 80) : special();
            if (rnd() % 4 == 0) l->inner = d;  // on the inner radius
            a[0] = bits_of(d), na = 1;
            break;
        }
        case L_LITPOINT: {
            CcLight* l = (CcLight*)t;
            float* rel = &l->relative.t.x;
            for (int k = 0; k < 3; ++k) rel[k] = uniform(-20, 20);
            for (int k = 0; k < 3; ++k) scratch[k] = bits_of(rel[k] + (rnd() % 30 ? uniform(-30, 30) : special()));
            float nn[3] = {uniform(-1, 1), uniform(-1, 1), uniform(-1, 1)};
            if (rnd() % 30 == 0) nn[rnd() % 3] = special();
            for (int k = 0; k < 3; ++k) scratch[3 + k] = bits_of(nn[k]);
            for (int k = 0; k < 3; ++k) scratch[6 + k] = bits_of(unit_f(30));
            a[0] = (u32)scratch, a[1] = (u32)(scratch + 3), a[2] = (u32)(scratch + 6), na = 3;
            break;
        }
        case L_PAINTOBJ:
        case L_PAINTROOM: {
            CcLight* l = paint_light();
            self = l;
            const bool sh = (rnd() % 3) != 0;
            if (op == L_PAINTOBJ) {
                a[0] = (u32)paint_object(l), a[1] = sh, na = 2;
            } else {
                u32* r = arena_zero(0x40);
                u32* head = nullptr;
                for (int n = (int)(rnd() % 4); n > 0; --n) {
                    u32* o = paint_object(l);
                    o[0x104 / 4] = (u32)head;
                    head = o;
                }
                r[8 / 4] = (u32)head;
                a[0] = (u32)r, a[1] = sh, na = 2;
            }
            break;
        }
        default: break;
        }
    }
    set_cw(cw);
    paint_stack();
    u32 st0[3] = {0, 0, 0};
    u32 ret = call_thiscall(fn, self, a, na, op == L_ATTEN ? st0 : nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) ret &= 0xff;
    else if (!ret_ptr) ret = 0;
    g_arena_on = false;
    if (ret) ++g_srt_rets;
    // The lights' "LightMap" materials copy a stack material's padding
    // (bytes 1-3), which is whatever the stack held: inside a recursive
    // SetRoom or after Duplicate's sprintf, the original's own earlier calls.
    // Left out (the world's list holds every material made).
    if (g_lights)
        for (u32* m = (u32*)s.world[0x60 / 4]; m; m = (u32*)m[0x14 / 4]) m[0] &= 0xff;
    if (op == L_PAINTOBJ && v == 0) {
        u32* o = (u32*)a[0];
        if (u32* mesh = (u32*)o[0x118 / 4])
            for (int i = 0; i < (int)mesh[0x118 / 4]; ++i)
                if (((u32**)mesh[0x124 / 4])[i][6]) ++g_cov_painted;
        CcLight* l = (CcLight*)self;
        if (a[1] && l->shadows && l->room) {
            alignas(16) static u32 line[20];
            call_thiscall(g_orig_line_ctor, line, nullptr, 0, nullptr);
            PhLine& pl = *(PhLine*)line;
            pl.follow = pl.dynamic = false;
            pl.room = (CcRoom*)((u32*)l->room)[0x2c / 4];
            pl.start = l->world.t;
            pl.end = {((float*)o)[0x84 / 4], ((float*)o)[0x88 / 4], ((float*)o)[0x8c / 4]};
            if (call_thiscall(g_orig_line_bsp, line, nullptr, 0, nullptr) & 0xff) ++g_cov_hits;
        }
    }
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < NC_COUNT; ++c)
                if (x == g_node_vft[d][c]) x = 0x7ff7f000u + (u32)c;
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 3; ++c)
                if (x == g_paint_vft[d][c]) x = 0x7ff7f020u + (u32)c;
        if (x == g_bp_vft[0] || x == g_bp_vft[1]) x = 0x7ff7f010u;
        out[k++] = x;
    }
    if (op == L_ATTEN) out[k++] = st0[0], out[k++] = st0[1], out[k++] = st0[2] & 0xffff;
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    return k;
}

static int run_srtnodes(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    const void* fns[2][SRT_COUNT];
    bool any = false;
    for (int op = 0; op < SRT_COUNT; ++op) {
        fns[0][op] = GetProcAddress(orig, kSrtOps[op].name);
        fns[1][op] = GetProcAddress(ours, kSrtOps[op].name);
        if (!fns[0][op] || !fns[1][op]) {
            printf("%-42s missing export\n", kSrtOps[op].label);
            return 1;
        }
        if (fns[0][op] != fns[1][op] && (!filter || filter_hit(kSrtOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < NC_COUNT; ++c) {
            g_node_ctor[d][c] = GetProcAddress(d ? ours : orig, kNodeCtor[c]);
            g_node_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kNodeVft[c]);
        }
    for (int d = 0; d < 2; ++d) g_bp_vft[d] = (u32)GetProcAddress(d ? ours : orig, "??_7CcBlueprint@@6B@");
    memcpy(g_box_vft, (const void*)g_node_vft[0][NC_SRT], sizeof g_box_vft);
    {
        void (BoxNode::*f)(CcCoord3d&, CcCoord3d&, bool) = &BoxNode::calc;
        memcpy(&g_box_vft[9], &f, 4);
    }
    g_blueprint_ctor = GetProcAddress(orig, "??0CcBlueprint@@IAE@PAVCcNull@@PAVCcWorld@@@Z");
    g_light_blueprint_ctor = GetProcAddress(orig, "??0CcBlueprint@@IAE@PAVCcLight@@PAVCcWorld@@@Z");
    g_light_set_light_map = GetProcAddress(orig, "?SetLightMap@CcLight@@QAEXPAVGtTexture@@@Z");
    g_orig_line_ctor = GetProcAddress(orig, "??0PhLine@@QAE@XZ");
    g_orig_line_bsp = GetProcAddress(orig, "?GetBspCollision@PhLine@@QAE_NXZ");
    {
        static const char* const vft[3] = {"??_7CcPolyPaintFlat@@6B@", "??_7CcPolyPaintTri@@6B@", "??_7CcPolyPaintTriF@@6B@"};
        static const char* const ctor[3] = {"??0CcPolyPaintFlat@@QAE@AAVCcColorInt@@@Z", "??0CcPolyPaintTri@@QAE@AAVCcColorInt@@00@Z",
                                            "??0CcPolyPaintTriF@@QAE@AAVCcColorFltA@@00@Z"};
        for (int k = 0; k < 3; ++k) {
            for (int d = 0; d < 2; ++d) g_paint_vft[d][k] = (u32)GetProcAddress(d ? ours : orig, vft[k]);
            g_paint_ctor[k] = GetProcAddress(orig, ctor[k]);
        }
    }
    g_orig_world_rel = GetProcAddress(orig, "?GetWorldRelation@CcSrtNode@@QAE_NXZ");
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours) || !g_blueprint_ctor || !g_orig_world_rel) {
        printf("%-42s imports not found: skipped\n", "CcSrtNode");
        return 1;
    }
    const bool town = load_scene(orig) && g_nrooms > 0;
    int failures = 0;
    for (int op = 0; op < SRT_COUNT; ++op) {
        const SrtOpDef& o = kSrtOps[op];
        if (filter && !filter_hit(o.label, filter)) continue;
        if (fns[0][op] == fns[1][op]) continue;
        printf("%-42s ", o.label);
        fflush(nullptr);
        if ((op == P_TRACE || op == S_TRACE) && !town) {
            printf("no town scene: skipped\n");
            ++failures;
            continue;
        }
        Stat sd = {};
        int shown = 0;
        g_srt_rets = 0;
        g_cov_painted = g_cov_hits = 0;
        const bool big = op == L_PAINTOBJ || op == L_PAINTROOM || op == L_LITPOINT || op == L_ATTEN || op == L_CAMREL;
        if ((op == L_PAINTOBJ || op == L_PAINTROOM) && !town) {
            printf("no town scene: skipped\n");
            ++failures;
            continue;
        }
        const int n = big ? iterations / 4 : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 16], wb[1 << 16];
            const u64 seed = 0x5a7u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = srt_run(0, fns[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = srt_run(1, fns[1][op], op, wb, cw); });
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, m = 0; i < na && i < nb && m < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++m;
            }
        }
        g_srt_rets /= 2;
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        if (op == L_PAINTOBJ)
            printf("%8u %12s %22s %22s  (%u polygons painted; %u of the shadowed cases' rays hit the BSP)\n", sd.n,
                   ok ? "exact" : "DIFF", "(arena)", "", g_cov_painted, g_cov_hits);
        else
            printf("%8u %12s %22s %22s  (%u non-zero results)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "", g_srt_rets);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace srt_test
using srt_test::run_srtnodes;
