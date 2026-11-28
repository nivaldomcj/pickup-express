// Included by ccdiff.cpp after streams.inc. CcPosition, CcOrientation,
// CcPosNode, CcSrtNode, CcNamedSrtNode and CcNull (docs/cc-replacement.md,
// "Step 4.3"), in the mesh test's arena (operator new / delete, _strdup and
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

#include "../srtnode.h"

namespace srt_test {  // its op names clash with the other tests'

enum SrtOpKind { K_POS, K_ORI, K_PN, K_SRT, K_NAMED, K_NULL };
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
};

// ---- the scene -------------------------------------------------------------------

enum { NC_SRT, NC_NAMED, NC_NULL };
static const u32 kNodeSize[3] = {0xf8, 0x100, 0x118};
static const char* const kNodeCtor[3] = {"??0CcSrtNode@@QAE@XZ", "??0CcNamedSrtNode@@QAE@XZ", "??0CcNull@@QAE@XZ"};
static const char* const kNodeVft[3] = {"??_7CcSrtNode@@6B@", "??_7CcNamedSrtNode@@6B@", "??_7CcNull@@6B@"};
static const void* g_node_ctor[2][3];
static u32 g_node_vft[2][3];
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
        int c = (int)(rnd() % 3);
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
        if (s.cls[i] != NC_NULL) t->room = (rnd() & 1) ? (CcRoom*)s.rooms[rnd() % 3] : nullptr;
        if (s.cls[i] != NC_SRT) {
            CcName& nm = ((CcNamedSrtNode*)t)->name();
            nm.name = arena_str((rnd() % 6) ? (int)(rnd() % (u32)kStrPoolN) : -1);
            nm.prefix = arena_str((rnd() % 3) ? (int)(rnd() % (u32)kStrPoolN) : -1);
        }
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
    const bool dup = op == U_DUPLICATE;
    static SrtScene s;
    set_cw(cw);
    // GetByName and ClearNames take every child for a named node; Duplicate
    // needs a room on every null (its world gets the blueprints)
    const int min_class = (op == N_BYNAME || op == N_CLEARNAMES) ? NC_NAMED : NC_SRT;
    srt_build(s, v, trace, min_class, op == S_CALCBOX_HALF || op == S_CALCBOX);
    if (dup)  // the copies' blueprints need the rooms' world
        for (int i = 0; i < s.n; ++i)
            if (s.cls[i] == NC_NULL && !s.node[i]->room) attach_null((CcNull*)s.node[i], (CcRoom*)s.rooms[rnd() % 3]);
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
        const int c = kind == K_SRT ? NC_SRT : kind == K_NAMED ? NC_NAMED : NC_NULL;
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
        case U_CTOR: {
            u32* p = (u32*)arena_alloc(kNodeSize[c]);
            for (u32 k = 0; k < kNodeSize[c] / 4; ++k) p[k] = rnd();
            self = p, ret_ptr = true;
            break;
        }
        case S_COPY:
        case N_COPY:
        case U_COPY: {
            u32* p = (u32*)arena_alloc(kNodeSize[c]);
            for (u32 k = 0; k < kNodeSize[c] / 4; ++k) p[k] = rnd();
            self = p, a[0] = (u32)t, na = 1, ret_ptr = true;
            break;
        }
        case S_ASSIGN:
        case N_ASSIGN:
        case U_ASSIGN: a[0] = (u32)s.node[pick_node(s, c)], na = 1, ret_ptr = true; break;
        case S_SETROOM:
        case U_SETROOM: a[0] = (rnd() % 4) ? (u32)fake_room : 0, a[1] = rec, na = 2; break;
        case S_HIDE: case S_UNHIDE: case S_CREATEBSP: case S_ENABLEBSP: case S_DISABLEBSP:
        case U_HIDE: case U_UNHIDE: a[0] = rec, na = 1; break;
        case S_CREATELOADED:
        case U_CREATELOADED: a[0] = (u32)s.loaded, a[1] = rnd(), na = 2; break;
        case S_DUPLICATE: a[0] = (u32)s.node[rnd() % (u32)s.n], a[1] = rec, a[2] = 0, na = 3, ret_ptr = true; break;
        case U_DUPLICATE: {
            if (!t->room) attach_null((CcNull*)t, fake_room);
            static char suffix[8];
            const int si = (int)(rnd() % 4);
            const char* sv = si == 0 ? "_dup" : si == 1 ? "2" : "";
            for (int k = 0; (suffix[k] = sv[k]) != 0; ++k) {}
            a[0] = (u32)pick_outside(s, t, !rec), a[1] = rec, a[2] = si == 3 ? 0 : (u32)suffix, na = 3, ret_ptr = true;
            break;
        }
        case S_CALCBOX_HALF: a[0] = (u32)scratch, a[1] = rec, na = 2; break;
        case S_CALCBOX: a[0] = (u32)scratch, a[1] = (u32)(scratch + 3), a[2] = rec, na = 3; break;
        case S_ISOBJECT: case S_ISNULL: case S_ISLIGHT: case U_ISNULL: ret_bool = true; break;
        case S_VAMPIRE: case S_OBJECTID: case S_AMBIENCE: a[0] = rnd(), a[1] = rec, na = 2; break;
        case S_WORLD: ret_bool = true; break;
        case S_NODEREL: a[0] = (u32)s.node[rnd() % (u32)s.n], na = 1, ret_bool = true; break;
        case S_SETPARENT:
        case S_LINK: a[0] = (u32)pick_outside(s, t, true), na = 1; break;
        case S_NEWPARENT: a[0] = (u32)s.node[rnd() % (u32)s.n], na = 1; break;
        case S_TRACE:
        case S_GETROOM:
        case N_GETBP:
        case U_GETBP: ret_ptr = true; break;
        case S_GETROT: a[0] = (u32)scratch, na = 1; break;
        case N_BYNAME: {
            const int j = pick_node(s, NC_NAMED);
            const char* nm = ((CcNamedSrtNode*)s.node[j])->name().name;
            char* q = (rnd() % 3 && nm) ? (char*)hook_strdup(nm) : arena_str((int)(rnd() % (u32)kStrPoolN));
            a[0] = (u32)q, na = 1, ret_ptr = true;
            break;
        }
        case U_ADDTOROOM:
        case U_CLONE: a[0] = (u32)fake_room, na = 1, ret_ptr = true; break;
        case U_ATTACH: a[0] = (u32)fake_room, na = 1, ret_bool = true; break;
        case U_MAKEBP: a[0] = (u32)s.world, na = 1, ret_ptr = true; break;
        default: break;
        }
    }
    set_cw(cw);
    paint_stack();
    u32 ret = call_thiscall(fn, self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) ret &= 0xff;
    else if (!ret_ptr) ret = 0;
    g_arena_on = false;
    if (ret) ++g_srt_rets;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 3; ++c)
                if (x == g_node_vft[d][c]) x = 0x7ff7f000u + (u32)c;
        if (x == g_bp_vft[0] || x == g_bp_vft[1]) x = 0x7ff7f010u;
        out[k++] = x;
    }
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
        if (fns[0][op] != fns[1][op] && (!filter || strstr(kSrtOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d)
        for (int c = 0; c < 3; ++c) {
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
    g_orig_world_rel = GetProcAddress(orig, "?GetWorldRelation@CcSrtNode@@QAE_NXZ");
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours) || !g_blueprint_ctor || !g_orig_world_rel) {
        printf("%-42s imports not found: skipped\n", "CcSrtNode");
        return 1;
    }
    const bool town = load_scene(orig) && g_nrooms > 0;
    int failures = 0;
    for (int op = 0; op < SRT_COUNT; ++op) {
        const SrtOpDef& o = kSrtOps[op];
        if (filter && !strstr(o.label, filter)) continue;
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
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 15], wb[1 << 15];
            const u64 seed = 0x5a7u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            const int na = srt_run(0, fns[0][op], op, wa, cw);
            g_rng = seed;
            const int nb = srt_run(1, fns[1][op], op, wb, cw);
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
        printf("%8u %12s %22s %22s  (%u non-zero results)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "", g_srt_rets);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace srt_test
using srt_test::run_srtnodes;
