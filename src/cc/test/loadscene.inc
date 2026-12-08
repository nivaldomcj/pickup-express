// Included by ccdiff.cpp after bspbuild.inc. CcLoadableEntity, CcLoadedEntity
// and its records, CcLoadedScene, CcBlueprint and CcObjectContainer
// (docs/port/cc-replacement.md, "Step 4.4.2"), in the mesh test's arena.
//
// Each run builds a fake world and a loaded scene with 0-4 entities of each
// kind: materials (the original's CcMaterial, some equal to others), rooms,
// meshes (with polygon lists pointing at the materials), objects, nulls (the
// original's or our CcNull, in fake rooms), lights (with a material) and
// blueprints (either DLL's constructor), each with a name from the string
// pool, and their records made by either DLL's constructors (some entities
// get a second record, replacing the first). Then one function runs.
// MakeInstance runs on null blueprints only (an object or light instance
// needs the original's CcObject or CcLight machinery and a real room).
// Compared: the used arena (vftables as tokens), deletes and frees in order,
// the result.

#include "../loaded.h"

namespace ld_test {

struct LdOp {
    const char* label;
    const char* name;
};
#define LD_OPS(X)                                                                                                  \
    X(LE_CTOR, "CcLoadableEntity::CcLoadableEntity", "??0CcLoadableEntity@@QAE@XZ")                                \
    X(LE_DTOR, "CcLoadableEntity::~CcLoadableEntity", "??1CcLoadableEntity@@QAE@XZ")                               \
    X(LE_ASSIGN, "CcLoadableEntity::operator=", "??4CcLoadableEntity@@QAEAAV0@ABV0@@Z")                            \
    X(E_CTOR, "CcLoadedEntity::CcLoadedEntity", "??0CcLoadedEntity@@IAE@XZ")                                       \
    X(E_DTOR, "CcLoadedEntity::~CcLoadedEntity", "??1CcLoadedEntity@@IAE@XZ")                                      \
    X(E_ASSIGN, "CcLoadedEntity::operator=", "??4CcLoadedEntity@@QAEAAV0@ABV0@@Z")                                 \
    X(E_LINK, "CcLoadedEntity::Link", "?Link@CcLoadedEntity@@IAEXPAPAV1@@Z")                                       \
    X(R_MAT, "CcLoadedMaterial::CcLoadedMaterial", "??0CcLoadedMaterial@@QAE@PAVCcLoadedScene@@PAVCcMaterial@@H@Z") \
    X(R_MESH, "CcLoadedMesh::CcLoadedMesh", "??0CcLoadedMesh@@QAE@PAVCcLoadedScene@@PAVCcMesh@@H@Z")               \
    X(R_OBJ, "CcLoadedObject::CcLoadedObject", "??0CcLoadedObject@@QAE@PAVCcLoadedScene@@PAVCcObject@@H@Z")       \
    X(R_ROOM, "CcLoadedRoom::CcLoadedRoom", "??0CcLoadedRoom@@QAE@PAVCcLoadedScene@@PAVCcRoom@@H@Z")               \
    X(R_NULL, "CcLoadedNull::CcLoadedNull", "??0CcLoadedNull@@QAE@PAVCcLoadedScene@@PAVCcNull@@H@Z")               \
    X(R_LIGHT, "CcLoadedLight::CcLoadedLight", "??0CcLoadedLight@@QAE@PAVCcLoadedScene@@PAVCcLight@@H@Z")          \
    X(R_BP, "CcLoadedBlueprint::CcLoadedBlueprint", "??0CcLoadedBlueprint@@QAE@PAVCcLoadedScene@@PAVCcBlueprint@@H@Z") \
    X(RD_MAT, "CcLoadedMaterial::~CcLoadedMaterial", "??1CcLoadedMaterial@@QAE@XZ")                                \
    X(RD_MESH, "CcLoadedMesh::~CcLoadedMesh", "??1CcLoadedMesh@@QAE@XZ")                                           \
    X(RD_OBJ, "CcLoadedObject::~CcLoadedObject", "??1CcLoadedObject@@QAE@XZ")                                      \
    X(RD_ROOM, "CcLoadedRoom::~CcLoadedRoom", "??1CcLoadedRoom@@QAE@XZ")                                           \
    X(RD_NULL, "CcLoadedNull::~CcLoadedNull", "??1CcLoadedNull@@QAE@XZ")                                           \
    X(RD_LIGHT, "CcLoadedLight::~CcLoadedLight", "??1CcLoadedLight@@QAE@XZ")                                       \
    X(RD_BP, "CcLoadedBlueprint::~CcLoadedBlueprint", "??1CcLoadedBlueprint@@QAE@XZ")                              \
    X(RA_MAT, "CcLoadedMaterial::operator=", "??4CcLoadedMaterial@@QAEAAV0@ABV0@@Z")                               \
    X(RA_MESH, "CcLoadedMesh::operator=", "??4CcLoadedMesh@@QAEAAV0@ABV0@@Z")                                      \
    X(RA_OBJ, "CcLoadedObject::operator=", "??4CcLoadedObject@@QAEAAV0@ABV0@@Z")                                   \
    X(RA_ROOM, "CcLoadedRoom::operator=", "??4CcLoadedRoom@@QAEAAV0@ABV0@@Z")                                      \
    X(RA_NULL, "CcLoadedNull::operator=", "??4CcLoadedNull@@QAEAAV0@ABV0@@Z")                                      \
    X(RA_LIGHT, "CcLoadedLight::operator=", "??4CcLoadedLight@@QAEAAV0@ABV0@@Z")                                   \
    X(RA_BP, "CcLoadedBlueprint::operator=", "??4CcLoadedBlueprint@@QAEAAV0@ABV0@@Z")                              \
    X(S_CTOR, "CcLoadedScene::CcLoadedScene", "??0CcLoadedScene@@QAE@PAVCcWorld@@PAD@Z")                           \
    X(S_DTOR, "CcLoadedScene::~CcLoadedScene", "??1CcLoadedScene@@QAE@XZ")                                         \
    X(S_ASSIGN, "CcLoadedScene::operator=", "??4CcLoadedScene@@QAEAAV0@ABV0@@Z")                                   \
    X(S_OPTMAT, "CcLoadedScene::OptimizeMaterials", "?OptimizeMaterials@CcLoadedScene@@QAEXXZ")                    \
    X(SN_MESH, "CcLoadedScene::GetNextMesh", "?GetNextMesh@CcLoadedScene@@QAEPAVCcMesh@@PAV2@@Z")                  \
    X(SN_OBJ, "CcLoadedScene::GetNextObject", "?GetNextObject@CcLoadedScene@@QAEPAVCcObject@@PAV2@@Z")             \
    X(SN_MAT, "CcLoadedScene::GetNextMaterial", "?GetNextMaterial@CcLoadedScene@@QAEPAVCcMaterial@@PAV2@@Z")       \
    X(SN_ROOM, "CcLoadedScene::GetNextRoom", "?GetNextRoom@CcLoadedScene@@QAEPAVCcRoom@@PAV2@@Z")                  \
    X(SN_NULL, "CcLoadedScene::GetNextNull", "?GetNextNull@CcLoadedScene@@QAEPAVCcNull@@PAV2@@Z")                  \
    X(SN_LIGHT, "CcLoadedScene::GetNextLight", "?GetNextLight@CcLoadedScene@@QAEPAVCcLight@@PAV2@@Z")              \
    X(SN_BP, "CcLoadedScene::GetNextBlueprint", "?GetNextBlueprint@CcLoadedScene@@QAEPAVCcBlueprint@@PAV2@@Z")     \
    X(SB_MESH1, "CcLoadedScene::GetMeshByName", "?GetMeshByName@CcLoadedScene@@QAEPAVCcMesh@@PAD@Z")               \
    X(SB_MESH2, "CcLoadedScene::GetMeshByName(name, prefix)", "?GetMeshByName@CcLoadedScene@@QAEPAVCcMesh@@PAD0@Z") \
    X(SB_MESHR, "CcLoadedScene::GetMeshByReference", "?GetMeshByReference@CcLoadedScene@@QAEPAVCcMesh@@H@Z")       \
    X(SB_OBJ1, "CcLoadedScene::GetObjectByName", "?GetObjectByName@CcLoadedScene@@QAEPAVCcObject@@PAD@Z")          \
    X(SB_OBJ2, "CcLoadedScene::GetObjectByName(name, prefix)", "?GetObjectByName@CcLoadedScene@@QAEPAVCcObject@@PAD0@Z") \
    X(SB_OBJR, "CcLoadedScene::GetObjectByReference", "?GetObjectByReference@CcLoadedScene@@QAEPAVCcObject@@H@Z")  \
    X(SB_MAT1, "CcLoadedScene::GetMaterialByName", "?GetMaterialByName@CcLoadedScene@@QAEPAVCcMaterial@@PAD@Z")    \
    X(SB_MAT2, "CcLoadedScene::GetMaterialByName(name, prefix)", "?GetMaterialByName@CcLoadedScene@@QAEPAVCcMaterial@@PAD0@Z") \
    X(SB_MATR, "CcLoadedScene::GetMaterialByReference", "?GetMaterialByReference@CcLoadedScene@@QAEPAVCcMaterial@@H@Z") \
    X(SB_ROOM1, "CcLoadedScene::GetRoomByName", "?GetRoomByName@CcLoadedScene@@QAEPAVCcRoom@@PAD@Z")               \
    X(SB_ROOM2, "CcLoadedScene::GetRoomByName(name, prefix)", "?GetRoomByName@CcLoadedScene@@QAEPAVCcRoom@@PAD0@Z") \
    X(SB_ROOMR, "CcLoadedScene::GetRoomByReference", "?GetRoomByReference@CcLoadedScene@@QAEPAVCcRoom@@H@Z")       \
    X(SB_NULL1, "CcLoadedScene::GetNullByName", "?GetNullByName@CcLoadedScene@@QAEPAVCcNull@@PAD@Z")               \
    X(SB_NULL2, "CcLoadedScene::GetNullByName(name, prefix)", "?GetNullByName@CcLoadedScene@@QAEPAVCcNull@@PAD0@Z") \
    X(SB_NULLR, "CcLoadedScene::GetNullByReference", "?GetNullByReference@CcLoadedScene@@QAEPAVCcNull@@H@Z")       \
    X(SB_LIGHT1, "CcLoadedScene::GetLightByName", "?GetLightByName@CcLoadedScene@@QAEPAVCcLight@@PAD@Z")           \
    X(SB_LIGHT2, "CcLoadedScene::GetLightByName(name, prefix)", "?GetLightByName@CcLoadedScene@@QAEPAVCcLight@@PAD0@Z") \
    X(SB_LIGHTR, "CcLoadedScene::GetLightByReference", "?GetLightByReference@CcLoadedScene@@QAEPAVCcLight@@H@Z")   \
    X(SB_BP1, "CcLoadedScene::GetBlueprintByName", "?GetBlueprintByName@CcLoadedScene@@QAEPAVCcBlueprint@@PAD@Z")  \
    X(SB_BP2, "CcLoadedScene::GetBlueprintByName(name, prefix)", "?GetBlueprintByName@CcLoadedScene@@QAEPAVCcBlueprint@@PAD0@Z") \
    X(SB_BPR, "CcLoadedScene::GetBlueprintByReference", "?GetBlueprintByReference@CcLoadedScene@@QAEPAVCcBlueprint@@H@Z") \
    X(SS_NAME2, "CcLoadedScene::GetSrtNodeByName(name, prefix)", "?GetSrtNodeByName@CcLoadedScene@@QAEPAVCcNamedSrtNode@@PAD0@Z") \
    X(SS_NAME1, "CcLoadedScene::GetSrtNodeByName", "?GetSrtNodeByName@CcLoadedScene@@QAEPAVCcNamedSrtNode@@PAD@Z") \
    X(SS_REF, "CcLoadedScene::GetSrtNodeByReference", "?GetSrtNodeByReference@CcLoadedScene@@QAEPAVCcNamedSrtNode@@H@Z") \
    X(SE_NAME1, "CcLoadedScene::GetEntityByName", "?GetEntityByName@CcLoadedScene@@IAEPAVCcLoadedEntity@@PAV2@PAD@Z") \
    X(SE_NAME2, "CcLoadedScene::GetEntityByName(e, name, prefix)", "?GetEntityByName@CcLoadedScene@@IAEPAVCcLoadedEntity@@PAV2@PAD1@Z") \
    X(SE_REF, "CcLoadedScene::GetEntityByReference", "?GetEntityByReference@CcLoadedScene@@IAEPAVCcLoadedEntity@@PAV2@H@Z") \
    X(B_CMESH, "CcBlueprint::CcBlueprint(CcMesh*)", "??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z")               \
    X(B_CNULL, "CcBlueprint::CcBlueprint(CcNull*)", "??0CcBlueprint@@IAE@PAVCcNull@@PAVCcWorld@@@Z")               \
    X(B_CLIGHT, "CcBlueprint::CcBlueprint(CcLight*)", "??0CcBlueprint@@IAE@PAVCcLight@@PAVCcWorld@@@Z")            \
    X(B_COPY, "CcBlueprint::CcBlueprint(const&)", "??0CcBlueprint@@QAE@ABV0@@Z")                                   \
    X(B_ASSIGN, "CcBlueprint::operator=", "??4CcBlueprint@@QAEAAV0@ABV0@@Z")                                       \
    X(B_DTOR, "CcBlueprint::~CcBlueprint", "??1CcBlueprint@@MAE@XZ")                                               \
    X(B_LINK, "CcBlueprint::Link", "?Link@CcBlueprint@@IAEXXZ")                                                    \
    X(B_UNLINK, "CcBlueprint::UnLink", "?UnLink@CcBlueprint@@IAEXXZ")                                              \
    X(B_DELETE, "CcBlueprint::Delete", "?Delete@CcBlueprint@@QAEXXZ")                                              \
    X(B_FIRST, "CcBlueprint::GetFirst", "?GetFirst@CcBlueprint@@QAEPAV1@XZ")                                       \
    X(B_NEXT, "CcBlueprint::GetNext", "?GetNext@CcBlueprint@@QAEPAV1@XZ")                                          \
    X(B_PREV, "CcBlueprint::GetPrev", "?GetPrev@CcBlueprint@@QAEPAV1@XZ")                                          \
    X(B_MESH, "CcBlueprint::GetMesh", "?GetMesh@CcBlueprint@@QAEPAVCcMesh@@XZ")                                    \
    X(B_NULL, "CcBlueprint::GetNull", "?GetNull@CcBlueprint@@QAEPAVCcNull@@XZ")                                    \
    X(B_LIGHT, "CcBlueprint::GetLight", "?GetLight@CcBlueprint@@QAEPAVCcLight@@XZ")                                \
    X(B_NODE, "CcBlueprint::GetNode", "?GetNode@CcBlueprint@@QAEPAVCcNamedSrtNode@@XZ")                            \
    X(B_NAME, "CcBlueprint::GetName", "?GetName@CcBlueprint@@QAEPAVCcName@@XZ")                                    \
    X(B_INST, "CcBlueprint::MakeInstance", "?MakeInstance@CcBlueprint@@QAEPAVCcNamedSrtNode@@PAVCcRoom@@_N@Z")      \
    X(C_CTOR, "CcObjectContainer::CcObjectContainer", "??0CcObjectContainer@@QAE@XZ")                              \
    X(C_DTOR, "CcObjectContainer::~CcObjectContainer", "??1CcObjectContainer@@QAE@XZ")                             \
    X(C_ASSIGN, "CcObjectContainer::operator=", "??4CcObjectContainer@@QAEAAV0@ABV0@@Z")
enum LdOpId {
#define LD_ID(id, label, name) id,
    LD_OPS(LD_ID)
#undef LD_ID
        LD_COUNT
};
static const LdOp kLdOps[LD_COUNT] = {
#define LD_DEF(id, label, name) {label, name},
    LD_OPS(LD_DEF)
#undef LD_DEF
};

enum Kind { K_MAT, K_ROOM, K_MESH, K_OBJ, K_NULL, K_LIGHT, K_BP, K_N };
static const u32 kLoadable[K_N] = {0x10, 0x20, 0x100, 0x100, 0x100, 0x100, 4};
static const u32 kNameOff[K_N] = {0x2c, 0x48, 0xf8, 0xf8, 0xf8, 0xf8, 0};
static const int kRecordCtor[K_N] = {R_MAT, R_ROOM, R_MESH, R_OBJ, R_NULL, R_LIGHT, R_BP};
static const void* g_fn[2][LD_COUNT];
static const void* g_mat_ctor;  // the original's CcMaterial()
static const void* g_null_ctor[2];
static u32 g_vft[2][6];         // CcBlueprint, CcSrtNode, CcNamedSrtNode, CcNull, CcObjPolygon, CcSprite
static const char* const kLdVft[6] = {"??_7CcBlueprint@@6B@", "??_7CcSrtNode@@6B@", "??_7CcNamedSrtNode@@6B@",
                                      "??_7CcNull@@6B@", "??_7CcObjPolygon@@6B@", "??_7CcSprite@@6B@"};

// Objects of a fake room's lists, deleted through slot 0: they unlink
// themselves from their list (head given at +8), as the real objects do.
static u32 g_fake_vft[1];
struct FakeObj {
    void* del(int flags);
};
void* FakeObj::del(int) {
    u32* o = (u32*)this;
    u32* head = (u32*)o[2];
    *head = o[1];  // the next one
    hook_delete(o);
    return o;
}

static u32 g_cov[2];  // OptimizeMaterials runs that deleted materials; instances with children

struct LdScene {
    u32* world;
    u32* rooms[2];   // fake rooms (lists of nulls at +0x1c, world at +0x2c)
    CcLoadedScene* scene;
    void* ent[K_N][5];
    int n[K_N];
};

static int pick2(int v) {  // whose constructor
    const bool own = (rnd() & 1) != 0;
    return (v == 1 && own) ? 1 : 0;
}

static void name_at(void* e, u32 off) {
    CcName* nm = (CcName*)((char*)e + off);
    nm->name = arena_str((rnd() % 6) ? (int)(rnd() % (u32)kStrPoolN) : -1);
    nm->prefix = arena_str((rnd() % 3) ? (int)(rnd() % (u32)kStrPoolN) : -1);
}

static void ld_build(LdScene& s, int v, bool nulls_real) {
    s.world = srt_test::arena_zero(0x80);
    for (u32*& r : s.rooms) {
        r = srt_test::arena_zero(0x60);
        r[0x2c / 4] = (u32)s.world;
    }
    {
        void* p = arena_alloc(0x2c);
        const u32 a[2] = {(u32)s.world, (u32)arena_str((int)(rnd() % (u32)kStrPoolN))};
        call_thiscall(g_fn[pick2(v)][S_CTOR], p, a, 2, nullptr);
        s.scene = (CcLoadedScene*)p;
    }
    for (int k = 0; k < K_N; ++k) s.n[k] = (int)(rnd() % 5);
    // entities
    for (int i = 0; i < s.n[K_MAT]; ++i) {
        u32* m = (u32*)arena_alloc(0x60);
        call_thiscall(g_mat_ctor, m, nullptr, 0, nullptr);
        if (i && (rnd() & 1)) {  // equal to an earlier one (the fields operator== compares)
            const u32* src = (const u32*)s.ent[K_MAT][rnd() % (u32)i];
            memcpy(m, src, 0x10);
            memcpy(m + 13, src + 13, 0x2c);
        }
        else {
            static const int kW[7] = {1, 2, 3, 13, 14, 20, 21};
            for (int w : kW) if (rnd() & 1) m[w] = rnd() % 3;
        }
        name_at(m, 0x2c);
        s.ent[K_MAT][i] = m;
    }
    for (int i = 0; i < s.n[K_ROOM]; ++i) {
        u32* r = srt_test::arena_zero(0x60);
        name_at(r, 0x48);
        s.ent[K_ROOM][i] = r;
    }
    for (int k = K_MESH; k <= K_LIGHT; ++k)
        for (int i = 0; i < s.n[k]; ++i) {
            u32* e;
            if (k == K_NULL && nulls_real) {
                const bool own = (rnd() & 1) != 0;
                e = (u32*)arena_alloc(0x118);
                call_thiscall(g_null_ctor[(v == 1 && own) ? 1 : 0], e, nullptr, 0, nullptr);
                ((CcNull*)e)->rot_mode = 0;
                srt_test::attach_null((CcNull*)e, (CcRoom*)s.rooms[rnd() % 2]);
            } else {
                e = srt_test::arena_zero(0x140);
            }
            name_at(e, 0xf8);
            if (k == K_MESH)  // polygons: next, ..., material at +0x14
                for (int p = (int)(rnd() % 4); p; --p) {
                    u32* q = srt_test::arena_zero(0x18);
                    q[0] = e[0x11c / 4];
                    q[5] = s.n[K_MAT] ? (u32)s.ent[K_MAT][rnd() % (u32)s.n[K_MAT]] : rnd();
                    e[0x11c / 4] = (u32)q;
                }
            if (k == K_LIGHT) e[0x130 / 4] = s.n[K_MAT] ? (u32)s.ent[K_MAT][rnd() % (u32)s.n[K_MAT]] : 0;
            s.ent[k][i] = e;
        }
    for (int i = 0; i < s.n[K_BP]; ++i) {
        const int nk = (int)(rnd() % 3);  // node kind: mesh, null, light
        const int kk = nk == 0 ? K_MESH : nk == 1 ? K_NULL : K_LIGHT;
        void* node = s.n[kk] ? s.ent[kk][rnd() % (u32)s.n[kk]] : nullptr;
        if (!node) {  // a node outside the lists (a blueprint's name is its node's)
            node = srt_test::arena_zero(0x140);
            name_at(node, 0xf8);
        }
        void* b = arena_alloc(0x20);
        const u32 a[2] = {(u32)node, (u32)s.world};
        call_thiscall(g_fn[pick2(v)][nk == 0 ? B_CMESH : nk == 1 ? B_CNULL : B_CLIGHT], b, a, 2, nullptr);
        s.ent[K_BP][i] = b;
    }
    // records (some entities get two: the second replaces the first)
    for (int k = 0; k < K_N; ++k)
        for (int i = 0; i < s.n[k]; ++i)
            for (int t = (rnd() % 6) ? 1 : (k == K_MAT ? 1 : 2); t; --t) {
                if (rnd() % 8 == 0) break;  // no record
                void* r = arena_alloc(0x18);
                const u32 a[3] = {(u32)s.scene, (u32)s.ent[k][i], rnd() % 6};
                call_thiscall(g_fn[pick2(v)][kRecordCtor[k]], r, a, 3, nullptr);
            }
}

static char* lookup_name(const LdScene& s, int k, bool prefix) {
    if (s.n[k] && (rnd() % 3)) {
        void* e = s.ent[k][rnd() % (u32)s.n[k]];
        CcName* nm = (CcName*)((char*)e + kNameOff[k]);
        if (k == K_BP) {  // the node's name
            const CcBlueprint* b = (const CcBlueprint*)e;
            const void* node = b->mesh ? (const void*)b->mesh : b->null ? (const void*)b->null : (const void*)b->light;
            nm = node ? (CcName*)((char*)node + 0xf8) : nullptr;
        }
        if (nm) {
            const char* x = prefix ? nm->prefix : nm->name;
            if (x) return (char*)hook_strdup(x);
        }
    }
    return arena_str((int)(rnd() % (u32)kStrPoolN));
}
static CcLoadedEntity* list_of(const LdScene& s, int k) {
    CcLoadedEntity* const* l = &s.scene->meshes;
    static const int kIdx[K_N] = {2, 3, 0, 1, 4, 5, 6};  // scene list order: meshes, objects, materials, rooms, ...
    return l[kIdx[k]];
}

static int ld_run(int v, const void* fn, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_arena_on = true;
    set_cw(cw);
    static LdScene s;
    ld_build(s, v, op == B_INST || op == B_DELETE);
    u32* const scratch = (u32*)arena_alloc(0x40);
    for (int k = 0; k < 16; ++k) scratch[k] = rnd();
    void* self = s.scene;
    u32 a[4] = {0, 0, 0, 0};
    int na = 0;
    bool ret_val = false, ret_bool = false;
    auto any_record = [&](int k) -> CcLoadedEntity* {
        CcLoadedEntity* l = list_of(s, k);
        int c = 0;
        for (CcLoadedEntity* e = l; e; e = e->next) ++c;
        if (!c) return nullptr;
        for (int i = (int)(rnd() % (u32)c); i; --i) l = l->next;
        return l;
    };
    auto fresh = [&](u32 size) {
        u32* p = (u32*)arena_alloc(size);
        for (u32 k = 0; k < size / 4; ++k) p[k] = rnd();
        return p;
    };
    switch (op) {
    case LE_CTOR: self = fresh(4), ret_val = true; break;
    case LE_ASSIGN: self = fresh(4), a[0] = (u32)fresh(4), na = 1, ret_val = true; break;
    case LE_DTOR: {
        int k = (int)(rnd() % K_N);
        if (!s.n[k]) k = K_MAT;
        if (!s.n[k]) { self = fresh(4); ((u32*)self)[0] = 0; break; }
        self = (char*)s.ent[k][rnd() % (u32)s.n[k]] + kLoadable[k];
        break;
    }
    case E_CTOR: self = fresh(0x18), ret_val = true; break;
    case E_ASSIGN: case RA_MAT: case RA_MESH: case RA_OBJ: case RA_ROOM: case RA_NULL: case RA_LIGHT: case RA_BP:
        self = fresh(0x18), a[0] = (u32)fresh(0x18), na = 1, ret_val = true;
        break;
    case E_LINK: {
        u32* e = fresh(0x18);
        self = e;
        a[0] = (rnd() & 1) ? (u32)&s.scene->nulls : (u32)(scratch + 1), na = 1;
        if (a[0] == (u32)(scratch + 1)) scratch[1] = 0;
        break;
    }
    case E_DTOR: case RD_MAT: case RD_MESH: case RD_OBJ: case RD_ROOM: case RD_NULL: case RD_LIGHT: case RD_BP: {
        CcLoadedEntity* e = any_record((int)(rnd() % K_N));
        if (!e) e = (CcLoadedEntity*)srt_test::arena_zero(0x18);
        self = e;
        break;
    }
    case R_MAT: case R_MESH: case R_OBJ: case R_ROOM: case R_NULL: case R_LIGHT: case R_BP: {
        const int k = op == R_MAT ? K_MAT : op == R_MESH ? K_MESH : op == R_OBJ ? K_OBJ : op == R_ROOM ? K_ROOM
                    : op == R_NULL ? K_NULL : op == R_LIGHT ? K_LIGHT : K_BP;
        void* e;
        if (s.n[k]) e = s.ent[k][rnd() % (u32)s.n[k]];
        else if (k == K_BP) {
            e = arena_alloc(0x20);
            const u32 b[2] = {0, (u32)s.world};
            call_thiscall(g_fn[0][B_CNULL], e, b, 2, nullptr);
        } else e = srt_test::arena_zero(k == K_MAT ? 0x60 : 0x140);
        self = fresh(0x18);
        a[0] = (u32)s.scene, a[1] = (u32)e, a[2] = rnd() % 6, na = 3, ret_val = true;
        break;
    }
    case S_CTOR: self = fresh(0x2c), a[0] = (u32)s.world, a[1] = (u32)arena_str((int)(rnd() % (u32)kStrPoolN)), na = 2, ret_val = true; break;
    case S_ASSIGN: self = fresh(0x2c), a[0] = (u32)s.scene, na = 1, ret_val = true; break;
    case S_DTOR: case S_OPTMAT: break;
    case SN_MESH: case SN_OBJ: case SN_MAT: case SN_ROOM: case SN_NULL: case SN_LIGHT: case SN_BP: {
        const int k = op == SN_MESH ? K_MESH : op == SN_OBJ ? K_OBJ : op == SN_MAT ? K_MAT : op == SN_ROOM ? K_ROOM
                    : op == SN_NULL ? K_NULL : op == SN_LIGHT ? K_LIGHT : K_BP;
        // an entity with a record of this scene, or none
        void* e = nullptr;
        if (rnd() % 4) {
            CcLoadedEntity* r = any_record(k);
            if (r && r->owner) e = (char*)r->owner - kLoadable[k];
        }
        a[0] = (u32)e, na = 1, ret_val = true;
        break;
    }
    default:
        if (op >= SB_MESH1 && op <= SB_BPR) {
            static const int kK[7] = {K_MESH, K_OBJ, K_MAT, K_ROOM, K_NULL, K_LIGHT, K_BP};
            const int g = (op - SB_MESH1) / 3, w = (op - SB_MESH1) % 3, k = kK[g];
            if (w == 0) a[0] = (u32)lookup_name(s, k, false), na = 1;
            else if (w == 1) a[0] = (u32)lookup_name(s, k, false), a[1] = (u32)lookup_name(s, k, true), na = 2;
            else a[0] = rnd() % 7, na = 1;
            ret_val = true;
        } else if (op >= SS_NAME2 && op <= SE_REF) {
            static const int kN[4] = {K_NULL, K_OBJ, K_LIGHT, K_MESH};
            const int k = kN[rnd() % 4];
            if (op == SS_NAME2) a[0] = (u32)lookup_name(s, k, false), a[1] = (u32)lookup_name(s, k, true), na = 2;
            else if (op == SS_NAME1) a[0] = (u32)lookup_name(s, k, false), na = 1;
            else if (op == SS_REF) a[0] = rnd() % 7, na = 1;
            else {
                const int kk = (int)(rnd() % K_N);
                a[0] = (u32)list_of(s, kk);
                if (op == SE_NAME1) a[1] = (u32)lookup_name(s, kk, false), na = 2;
                else if (op == SE_NAME2) a[1] = (u32)lookup_name(s, kk, false), a[2] = (u32)lookup_name(s, kk, true), na = 3;
                else a[1] = rnd() % 7, na = 2;
            }
            ret_val = true;
        } else if (op >= B_CMESH && op <= B_CLIGHT) {
            const int kk = op == B_CMESH ? K_MESH : op == B_CNULL ? K_NULL : K_LIGHT;
            self = fresh(0x20);
            a[0] = s.n[kk] ? (u32)s.ent[kk][rnd() % (u32)s.n[kk]] : 0, a[1] = (u32)s.world, na = 2, ret_val = true;
        } else if (op == B_COPY || op == B_ASSIGN) {
            self = fresh(0x20);
            a[0] = s.n[K_BP] ? (u32)s.ent[K_BP][rnd() % (u32)s.n[K_BP]] : (u32)fresh(0x20), na = 1, ret_val = true;
        } else if (op >= B_DTOR && op <= B_INST) {
            if (!s.n[K_BP] || (op == B_INST && !s.n[K_NULL])) {
                g_arena_on = false;
                out[0] = 0;
                return 1;  // nothing to test in this scene (same for both)
            }
            CcBlueprint* b = (CcBlueprint*)s.ent[K_BP][rnd() % (u32)s.n[K_BP]];
            if (op == B_INST) {  // a null blueprint whose null has null children with blueprints
                CcNull* t = (CcNull*)s.ent[K_NULL][rnd() % (u32)s.n[K_NULL]];
                b->mesh = nullptr, b->null = t, b->light = nullptr;
                for (int i = 0; i < s.n[K_NULL]; ++i) {
                    CcNull* c = (CcNull*)s.ent[K_NULL][i];
                    if (c == t || (rnd() & 1) || c->parent || c->child) continue;
                    c->parent = t, c->prev = nullptr, c->next = t->child;
                    if (t->child) t->child->prev = c;
                    t->child = c;
                    if (rnd() & 1) {  // the child's own blueprint
                        void* cb = srt_test::arena_zero(0x20);
                        const u32 ca[2] = {(u32)c, (u32)s.world};
                        call_thiscall(g_fn[pick2(v)][B_CNULL], cb, ca, 2, nullptr);
                        c->blueprint = (CcBlueprint*)cb;
                    }
                }
                a[0] = (u32)s.rooms[rnd() % 2], a[1] = rnd() & 1, na = 2;
            }
            if (op == B_DELETE) {  // a null node (real when built so), with this blueprint
                if (s.n[K_NULL]) b->mesh = nullptr, b->null = (CcNull*)s.ent[K_NULL][0], b->light = nullptr;
                else b->mesh = nullptr, b->null = nullptr, b->light = nullptr;
                if (b->null) ((CcNull*)b->null)->blueprint = b;
            }
            self = b;
            ret_val = op != B_DTOR && op != B_LINK && op != B_UNLINK && op != B_DELETE;
        } else if (op == C_CTOR || op == C_ASSIGN) {
            self = fresh(0x1c);
            if (op == C_ASSIGN) a[0] = (u32)fresh(0x1c), na = 1;
            ret_val = true;
        } else if (op == C_DTOR) {  // a fake room's lists at room + 4
            u32* room = srt_test::arena_zero(0x60);
            u32* c = room + 1;
            for (int k = 0; k < 7; ++k)
                for (int i = (int)(rnd() % 4); i; --i) {
                    if (k == 0) {
                        c[0] = rnd();
                        continue;
                    }
                    if (k == 4) {  // a sprite in the room's list (+0x14), linked at +0x30 / +0x34
                        u32* sp = (u32*)arena_alloc(0x80);
                        for (int w = 0; w < 32; ++w) sp[w] = rnd();
                        sp[0xe] = (u32)room;
                        ((unsigned char*)sp)[0x4c] = 0;
                        sp[0xd] = 0;
                        sp[0xc] = c[4];
                        if (c[4]) ((u32*)c[4])[0xd] = (u32)sp;
                        c[4] = (u32)sp;
                        continue;
                    }
                    u32* o = (u32*)arena_alloc(0x10);
                    o[0] = (u32)g_fake_vft, o[1] = c[k], o[2] = (u32)&c[k], o[3] = rnd();
                    c[k] = (u32)o;
                }
            self = c;
        }
        break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    const int ndel_before = g_ndel;
    u32 ret = call_thiscall(fn, self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    if (ret_bool) ret &= 0xff;
    if (v == 0 && op == S_OPTMAT) {  // a material deleted (not just names freed)
        bool merged = false;
        for (int i = ndel_before; i < g_ndel; ++i) merged |= !(g_dels[i] & 0x80000000u);
        if (merged) ++g_cov[0];
    }
    if (v == 0 && op == B_INST && ret && ((CcSrtNode*)ret)->child) ++g_cov[1];
    if (!ret_val) ret = 0;
    g_arena_on = false;
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) {
        u32 x = w[i];
        for (int d = 0; d < 2; ++d)
            for (int c = 0; c < 6; ++c)
                if (x == g_vft[d][c]) x = 0x7ff7d000u + (u32)c;
        out[k++] = x;
    }
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret;
    out[k++] = leak;
    return k;
}

static int run_loaded(void* orig, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < LD_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig, kLdOps[op].name);
        g_fn[1][op] = GetProcAddress(ours, kLdOps[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kLdOps[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kLdOps[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d) {
        for (int c = 0; c < 6; ++c) g_vft[d][c] = (u32)GetProcAddress(d ? ours : orig, kLdVft[c]);
        g_null_ctor[d] = GetProcAddress(d ? ours : orig, "??0CcNull@@QAE@XZ");
    }
    g_mat_ctor = GetProcAddress(orig, "??0CcMaterial@@QAE@XZ");
    {
        void* (FakeObj::*f)(int) = &FakeObj::del;
        memcpy(&g_fake_vft[0], &f, 4);
    }
    if (!hook_heap(orig, ours) || !hook_strings(orig, ours) || !g_mat_ctor) {
        printf("%-42s imports not found: skipped\n", "CcLoadedScene");
        return 1;
    }
    int failures = 0;
    for (int op = 0; op < LD_COUNT; ++op) {
        const LdOp& o = kLdOps[op];
        if (filter && !filter_hit(o.label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", o.label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        u32 nonzero = 0;
        g_cov[0] = g_cov[1] = 0;
        const int n = iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 15], wb[1 << 15];
            const u64 seed = 0x10adu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = ld_run(0, g_fn[0][op], op, wa, cw); })) continue;
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = ld_run(1, g_fn[1][op], op, wb, cw); });
            arena_reset();
            if (na > 2 && wa[na - 2]) ++nonzero;
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, m = 0; i < na && i < nb && m < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (+0x%x): %08x vs %08x\n", i, i * 4, wa[i], wb[i]), ++m;
            }
        }
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u non-zero results", sd.n, ok ? "exact" : "DIFF", "(arena)", "", nonzero);
        if (op == S_OPTMAT) printf("; %u with merged materials", g_cov[0]);
        if (op == B_INST) printf("; %u instances with children", g_cov[1]);
        printf(")\n");
        fflush(nullptr);
    }
    return failures;
}

}  // namespace ld_test
using ld_test::run_loaded;
