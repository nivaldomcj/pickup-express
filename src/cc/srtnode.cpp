// Cc.dll's CcPosition, CcOrientation, CcPosNode, CcSrtNode, CcNamedSrtNode
// and CcNull, exported with the original names (srtnode.h), following the
// original code (docs/cc-replacement.md, "Step 4.3"). Addresses below are the
// original Cc.dll's.
//
// Floats are moved as dwords (a signalling NaN pattern must not go through
// the x87); arithmetic is done in 80-bit long double with the original's
// grouping (ccmath_impl.h). Objects live on the msvcrt heap; rooms, worlds,
// blueprints and loaded scenes are still the original's (CcOrig.dll's).
#include "srtnode.h"

#include "ccmath_impl.h"
#include "ccstring.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"

inline void* operator new(size_t, void* p) noexcept { return p; }

extern "C" {
int __cdecl sprintf(char* buf, const char* fmt, ...);
// The original's CcBlueprint(CcNull*, CcWorld*) (protected).
void* __thiscall cc_blueprint_ctor(void* self, CcNull* n, CcWorld* w) __asm__("??0CcBlueprint@@IAE@PAVCcNull@@PAVCcWorld@@@Z");
}

namespace {
using X = long double;
using pux::cc::F;

// ---- moves ------------------------------------------------------------------

inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void movn(void* d, const void* s, int n) {  // n dwords
    for (int i = 0; i < n; ++i) mov32(static_cast<unsigned*>(d) + i, static_cast<const unsigned*>(s) + i);
}
inline CcMatrixRot& rot_of(CcSRT& s) { return reinterpret_cast<CcMatrixRot&>(s); }

// ---- the original's objects --------------------------------------------------

inline CcNull*& first_null(CcRoom* r) { return *reinterpret_cast<CcNull**>(reinterpret_cast<char*>(r) + 0x1c); }
inline CcWorld* world_of(CcRoom* r) { return *reinterpret_cast<CcWorld**>(reinterpret_cast<char*>(r) + 0x2c); }

// CcLoadedEntity (0x18), in its scene's list (head at CcLoadedScene + 0x1c).
struct LoadedEntity {
    LoadedEntity* prev;   // +0x00
    LoadedEntity** head;  // +0x04  the list's head, or 0
    void** owner;         // +0x08  the CcLoadableEntity pointing at it, or 0
    void* object;         // +0x0c  for a null: its CcName
    int reference;        // +0x10
    LoadedEntity* next;   // +0x14
};
// 0x1001d9e0 ~CcLoadedEntity, inlined by ~CcNull and CreateLoadedEntity.
void unlink(LoadedEntity* e) {
    if (e->head) {
        if (e->next) e->next->prev = e->prev;
        if (e->prev) e->prev->next = e->next;
        else *e->head = e->next;
    }
    if (e->owner) *e->owner = nullptr;
}

// ---- transforms ----------------------------------------------------------------

// 0x100058d0 (also inlined): (d) in the space of s, d being a point minus s's
// translation: the rows of s's rotation, divided by its scale squared.
void to_local(float* out, X dx, X dy, X dz, const CcSRT& s) {
    const float* m = s.m;
    out[0] = F(((dz * m[2] + dy * m[1]) + dx * m[0]) * s.inv_scale2);
    out[1] = F(((dz * m[5] + dy * m[4]) + dx * m[3]) * s.inv_scale2);
    out[2] = F(((dz * m[8] + dy * m[7]) + dx * m[6]) * s.inv_scale2);
}
void to_local(CcCoord3d& p, const CcSRT& s) {
    to_local(&p.x, X(p.x) - s.t.x, X(p.y) - s.t.y, X(p.z) - s.t.z, s);
}

// CcPosNode's SetParent and GetWorldRelation (0x1001e660, 0x1001e5c0): local
// to world, each coordinate stored before the next.
void to_world_a(float* out, const float* l, const CcSRT& s) {
    const float* m = s.m;
    out[0] = F(((X(m[6]) * l[2] + X(m[3]) * l[1]) + X(m[0]) * l[0]) + s.t.x);
    out[1] = F(((X(m[1]) * l[0] + X(m[7]) * l[2]) + X(m[4]) * l[1]) + s.t.y);
    out[2] = F(((X(m[2]) * l[0] + X(m[8]) * l[2]) + X(m[5]) * l[1]) + s.t.z);
}
// CcPosNode::GetNodeRelation (0x1001e240): the same with other groupings,
// unrounded.
void to_world_b(X* out, const float* p, const CcSRT& s) {
    const float* m = s.m;
    out[0] = ((X(m[3]) * p[1] + X(m[6]) * p[2]) + X(m[0]) * p[0]) + s.t.x;
    out[1] = ((X(m[1]) * p[0] + X(m[4]) * p[1]) + X(m[7]) * p[2]) + s.t.y;
    out[2] = ((X(m[2]) * p[0] + X(m[5]) * p[1]) + X(m[8]) * p[2]) + s.t.z;
}
// CcPosNode::RetNodeRelation (0x1001e410): y and z grouped as x is.
void to_world_c(X* out, const float* p, const CcSRT& s) {
    const float* m = s.m;
    out[0] = ((X(m[3]) * p[1] + X(m[6]) * p[2]) + X(m[0]) * p[0]) + s.t.x;
    out[1] = ((X(m[4]) * p[1] + X(m[7]) * p[2]) + X(m[1]) * p[0]) + s.t.y;
    out[2] = ((X(m[5]) * p[1] + X(m[8]) * p[2]) + X(m[2]) * p[0]) + s.t.z;
}

inline unsigned bits(const float& f) { return __builtin_bit_cast(unsigned, f); }
inline X fabsx(X v) { return __builtin_fabsl(v); }

}  // namespace

// ---- CcPosition (0x10) ------------------------------------------------------------

CcPosition::CcPosition() {  // 0x10027e40
    CC_PROBE(PositionCtor);
    room = nullptr;
}
CcPosition& CcPosition::operator=(const CcPosition& b) {  // 0x100053f0
    CC_PROBE(PositionAssign);
    movn(this, &b, 4);
    return *this;
}
CcCoord3d& CcPosition::operator=(CcCoord3d& p) {  // 0x1000df00
    CC_PROBE(PositionAssignCoord);
    movn(&pos, &p, 3);
    return pos;
}
// 0x1000dd90
bool CcPosition::SetPosAndTracePortals(CcCoord3d& p, float) {
    CC_PROBE(PositionSetPosAndTracePortals);
    CcRoom* const r0 = room;
    if (!r0) {
        movn(&pos, &p, 3);
        return false;
    }
    PhLine line;
    line.room = r0;
    movn(&line.start, &pos, 3);
    movn(&line.end, &p, 3);
    CcRoom* r = line.GetPortalBspCollision();
    if (r == r0) r = nullptr;
    movn(&pos, &p, 3);
    if (!r) return false;
    room = r;
    return true;
}

// ---- CcOrientation (0x3c) -----------------------------------------------------------

CcOrientation::CcOrientation() {  // 0x1000df20
    CC_PROBE(OrientationCtor);
    pos.x = pos.y = pos.z = 0;
    room = nullptr;
    rot.Reset();
}
CcOrientation& CcOrientation::operator=(CcOrientation& b) {  // 0x1000dfe0
    CC_PROBE(OrientationAssign);
    movn(this, &b, 15);
    return *this;
}
CcCoord3d& CcOrientation::operator=(CcCoord3d& p) {  // 0x1000df00
    CC_PROBE(OrientationAssignCoord);
    movn(&pos, &p, 3);
    return pos;
}
CcMatrixRot& CcOrientation::operator=(CcMatrixRot& r) {  // 0x1000e020
    CC_PROBE(OrientationAssignRot);
    movn(&rot, &r, 11);
    return rot;
}
CcPosition& CcOrientation::operator=(CcPosition& p) {  // 0x1000e0f0
    CC_PROBE(OrientationAssignPosition);
    movn(this, &p, 4);
    return *reinterpret_cast<CcPosition*>(this);
}
CcRoom* CcOrientation::operator=(CcRoom* r) {  // 0x10001e70
    CC_PROBE(OrientationAssignRoom);
    room = r;
    return r;
}

// ---- CcPosNode (0x24) ------------------------------------------------------------------

CcPosNode::CcPosNode() {  // 0x1001e200: result is left as it was
    CC_PROBE(PosNodeCtor);
    node = nullptr;
    parent_hash = 0;
    rel_hash = 0;
    local.x = local.y = local.z = 0;
}
CcPosNode::~CcPosNode() { CC_PROBE(PosNodeDtor); }
CcPosNode& CcPosNode::operator=(const CcPosNode& b) {  // 0x1000aac0
    CC_PROBE(PosNodeAssign);
    movn(this, &b, 9);
    return *this;
}
void CcPosNode::NotifyChange() {  // 0x1001e230
    CC_PROBE(PosNodeNotifyChange);
    parent_hash = 0;
    rel_hash = 0;
}
// 0x1001e660
void CcPosNode::SetParent(CcSrtNode* p) {
    CC_PROBE(PosNodeSetParent);
    if (node) {
        node->GetWorldRelation();
        to_world_a(&result.x, &local.x, node->world);
        parent_hash = node->world_hash;
    } else {
        movn(&result, &local, 3);
    }
    rel_hash = 0;
    movn(&local, &result, 3);
    node = p;
    if (p) {
        p->GetWorldRelation();
        to_local(local, node->world);
    }
}
// 0x1001e5c0
void CcPosNode::GetWorldRelation() {
    CC_PROBE(PosNodeGetWorldRelation);
    if (!node) {
        rel_hash = 0;
        movn(&result, &local, 3);
        return;
    }
    node->GetWorldRelation();
    to_world_a(&result.x, &local.x, node->world);
    const int h = node->world_hash;
    rel_hash = 0;
    parent_hash = h;
}
// 0x1001e240
void CcPosNode::GetNodeRelation(CcSrtNode* n) {
    CC_PROBE(PosNodeGetNodeRelation);
    n->GetWorldRelation();
    if (!node) {
        if (rel_hash == n->world_hash) return;
        movn(&result, &local, 3);
        to_local(result, n->world);
        rel_hash = n->world_hash;
        return;
    }
    if (rel_hash == n->world_hash && parent_hash == node->world_hash) return;
    node->GetWorldRelation();
    movn(&result, &local, 3);
    X w[3];
    to_world_b(w, &result.x, node->world);
    result.x = F(w[0]);
    result.y = F(w[1]);
    result.z = F(w[2]);
    to_local(result, n->world);
    parent_hash = node->world_hash;
    rel_hash = n->world_hash;
}
// 0x1001e410: through the parent, the world z stays unrounded.
CcCoord3d CcPosNode::RetNodeRelation(CcSrtNode* n, CcCoord3d& p) {
    CC_PROBE(PosNodeRetNodeRelation);
    n->GetWorldRelation();
    const CcCoord3d& t = n->world.t;
    X dx, dy, dz;
    if (!node) {
        float q[3];
        movn(q, &p, 3);
        dx = X(q[0]) - t.x;
        dy = X(q[1]) - t.y;
        dz = X(q[2]) - t.z;
    } else {
        node->GetWorldRelation();
        float q[3];
        movn(q, &p, 3);
        X w[3];
        to_world_c(w, q, node->world);
        const float wx = F(w[0]), wy = F(w[1]);
        dx = X(wx) - t.x;
        dy = X(wy) - t.y;
        dz = w[2] - t.z;
    }
    float out[3];
    to_local(out, dx, dy, dz, n->world);
    rel_hash = n->world_hash;
    CcCoord3d r;
    movn(&r, out, 3);
    return r;
}

// ---- CcSrtNode (0xf8) -------------------------------------------------------------------

CcSrtNode::CcSrtNode() {  // 0x1000e120
    CC_PROBE(SrtCtor);
    new (axis_raw) CcAxisRot;
    unknown_f0 = true;
    room = nullptr;
    parent = child = next = prev = nullptr;
    world_hash = 0;
    scale = 1.0f;
    pos.x = pos.y = pos.z = 0;
    rot_mode = 0;
    rot.Reset();
}
// 0x10009f60, 0x1000a1c0: everything after the vftable, as dwords.
static void copy_srt(CcSrtNode* d, const CcSrtNode& s) {
    movn(&d->parent, &s.parent, (0xf0 - 4) / 4);
    d->unknown_f0 = s.unknown_f0;
    d->room = s.room;
}
CcSrtNode::CcSrtNode(const CcSrtNode& b) {
    CC_PROBE(SrtCopyCtor);
    copy_srt(this, b);
}
CcSrtNode& CcSrtNode::operator=(const CcSrtNode& b) {
    CC_PROBE(SrtAssign);
    copy_srt(this, b);
    return *this;
}
// 0x1000e270: the children go to this node's parent (keeping their world
// transforms), then the node leaves its parent.
CcSrtNode::~CcSrtNode() {
    CC_PROBE(SrtDtor);
    UnlinkFromHierarchy();
}

void CcSrtNode::NotifyChange() {  // 0x1000e520
    CC_PROBE(SrtNotifyChange);
    world_hash = 0;
    rel_hash = 0;
}
// 0x1000e530: the world rotation and translation bits times primes (the
// scale terms are left out). Wraps around.
void CcSrtNode::CalcHashValue() {
    CC_PROBE(SrtCalcHashValue);
    const float* m = world.m;
    world_hash = (int)(bits(m[8]) * 43u + bits(m[7]) * 37u + bits(world.t.z) * 7u + bits(m[6]) * 31u +
                       bits(world.t.y) * 5u + bits(m[5]) * 29u + bits(world.t.x) * 3u + bits(m[4]) * 23u +
                       bits(m[3]) * 19u + bits(m[2]) * 17u + bits(m[1]) * 13u + bits(m[0]) * 11u);
}
// 0x1000ef20. A rotation mode other than 0, 1, 2 uses an uninitialised
// matrix, as in the original.
bool CcSrtNode::GetWorldRelation() {
    CC_PROBE(SrtGetWorldRelation);
    const int old = world_hash;
    if (!parent) {
        if (old) return false;
    } else {
        parent->GetWorldRelation();
        const int ph = parent->world_hash;
        if (parent_hash == ph && world_hash != 0) return false;
        parent_hash = ph;
    }
    CcMatrixRot tmp;
    CcMatrixRot* r = &tmp;
    switch (rot_mode) {
    case 0: r = &rot; break;
    case 1: tmp.FromAxisRot(axis(), scale); break;
    case 2: tmp.FromQuat(quat, scale); break;
    default: break;
    }
    if (!parent) {
        world.CopyMatrixRot(*r);
        movn(&world.t, &pos, 3);
    } else {
        world.InheritParentSRT(parent->world, *r, pos);
    }
    CalcHashValue();
    if (old != world_hash) rel_hash = 0;
    return true;
}
// 0x1000ec50: relative = the world transform in n's space, cached by n's hash.
bool CcSrtNode::GetNodeRelation(CcSrtNode* n) {
    CC_PROBE(SrtGetNodeRelation);
    GetWorldRelation();
    n->GetWorldRelation();
    if (rel_hash == n->world_hash) return false;
    movn(&relative, &world, 14);
    rot_of(relative).ConvertToBase(rot_of(n->world));
    to_local(relative.t, n->world);
    rel_hash = n->world_hash;
    return true;
}
// 0x1000e9c0: the local transform becomes the world one expressed in p's
// space (the rotation mode is kept: in modes 1 and 2 the new matrix is not used).
void CcSrtNode::SetParent(CcSrtNode* p) {
    CC_PROBE(SrtSetParent);
    GetWorldRelation();
    LinkAsChildOf(p);
    movn(&rot, &world, 11);
    movn(&pos, &world.t, 3);
    if (p) {
        p->GetWorldRelation();
        rot.ConvertToBase(rot_of(p->world));
        to_local(pos, p->world);
    }
}
// 0x1000e410: children first, then the node through its deleting destructor.
void CcSrtNode::DeleteHierarchy() {
    CC_PROBE(SrtDeleteHierarchy);
    for (CcSrtNode* c = child; c;) {
        CcSrtNode* n = c->next;
        c->DeleteHierarchy();
        c = n;
    }
    delete this;
}
// 0x1000e7b0: the root's room, then the portals crossed from each parent's
// world position to its child's.
CcRoom* CcSrtNode::TraceRoomFromRoot() {
    CC_PROBE(SrtTraceRoomFromRoot);
    if (!parent) return room;
    GetWorldRelation();
    float start[3];
    movn(start, &parent->world.t, 3);
    CcRoom* r = parent->TraceRoomFromRoot();
    if (r) {
        PhLine line;
        movn(&line.start, start, 3);
        movn(&line.end, &world.t, 3);
        line.room = r;
        CcRoom* r2 = line.GetPortalBspCollision();
        if (r2 != r && r2) r = r2;
    }
    return r;
}
void CcSrtNode::SetMatrixRotation() {  // 0x1000f2f0
    CC_PROBE(SrtSetMatrixRotation);
    rot_mode = 0;
    rot.Reset();
}
void CcSrtNode::SetAxisRotation() {  // 0x1000f310: the order is kept
    CC_PROBE(SrtSetAxisRotation);
    rot_mode = 1;
    axis().x = axis().y = axis().z = 0;
}
void CcSrtNode::SetQuatRotation() {  // 0x1000f330
    CC_PROBE(SrtSetQuatRotation);
    rot_mode = 2;
    quat.q[0] = 1.0f;
    quat.q[1] = quat.q[2] = quat.q[3] = 0;
}
void CcSrtNode::GetRotation(CcMatrixRot& r) {  // 0x1000f360
    CC_PROBE(SrtGetRotation);
    if (rot_mode == 0) movn(&r, &rot, 11);
    else if (rot_mode == 1) r.FromAxisRot(axis(), scale);
    else if (rot_mode == 2) r.FromQuat(quat, scale);
}
CcRoom* CcSrtNode::GetRoom() {  // 0x1000f680
    CC_PROBE(SrtGetRoom);
    return room;
}

// The virtual functions: the base versions only pass the call on to the
// children (by vftable slot), when asked to.
void CcSrtNode::SetRoom(CcRoom* r, bool recurse) {  // 0x1000f640
    CC_PROBE(SrtSetRoom);
    room = r;
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetRoom(r, true);
}
void CcSrtNode::Hide(bool recurse) {  // 0x10010aa0 (shared with CcNull)
    CC_PROBE(SrtHide);
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->Hide(true);
}
void CcSrtNode::Unhide(bool recurse) {  // 0x10010ad0 (shared with CcNull)
    CC_PROBE(SrtUnhide);
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->Unhide(true);
}
void CcSrtNode::CreateDynamicBsp(bool recurse) {  // 0x1000f690
    CC_PROBE(SrtCreateDynamicBsp);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->CreateDynamicBsp(recurse);
}
void CcSrtNode::EnableDynamicBsp(bool recurse) {  // 0x1000f870
    CC_PROBE(SrtEnableDynamicBsp);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->EnableDynamicBsp(recurse);
}
void CcSrtNode::DisableDynamicBsp(bool recurse) {  // 0x1000f900
    CC_PROBE(SrtDisableDynamicBsp);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->DisableDynamicBsp(recurse);
}
void CcSrtNode::CreateLoadedEntity(CcLoadedScene*, int) { CC_PROBE(SrtCreateLoadedEntity); }  // 0x1000f980
CcSrtNode* CcSrtNode::Duplicate(CcSrtNode*, bool, char*) {  // 0x10009f40
    CC_PROBE(SrtDuplicate);
    return nullptr;
}
// 0x1000f990: half the size of the children's box (CalcBox(max, min) from
// +-FLT_MAX), as the larger distance from the node's world position on each
// axis. The x distance to the max corner is compared unrounded.
void CcSrtNode::CalcBox(CcCoord3d& half, bool recurse) {
    CC_PROBE(SrtCalcBoxHalf);
    CcCoord3d mx = {-3.40282347e38f, -3.40282347e38f, -3.40282347e38f};
    CcCoord3d mn = {3.40282347e38f, 3.40282347e38f, 3.40282347e38f};
    CalcBox(mx, mn, recurse);
    const CcCoord3d& t = world.t;
    const X ax = fabsx(X(mx.x) - t.x);
    const float ay = F(X(mx.y) - t.y), az = F(X(mx.z) - t.z);
    const float bx = F(X(mn.x) - t.x), by = F(X(mn.y) - t.y), bz = F(X(mn.z) - t.z);
    const X bxa = fabsx(X(bx));
    half.x = ax > bxa ? F(ax) : F(bxa);
    const X aya = fabsx(X(ay)), bya = fabsx(X(by));
    half.y = aya > bya ? F(aya) : F(bya);
    const X aza = fabsx(X(az)), bza = fabsx(X(bz));
    half.z = aza > bza ? F(aza) : F(bza);
}
void CcSrtNode::CalcBox(CcCoord3d& max, CcCoord3d& min, bool recurse) {  // 0x1000fc50
    CC_PROBE(SrtCalcBox);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->CalcBox(max, min, recurse);
}
bool CcSrtNode::IsObject() {  // 0x10009f50 (the three share it)
    CC_PROBE(SrtIsObject);
    return false;
}
bool CcSrtNode::IsNull() {
    CC_PROBE(SrtIsNull);
    return false;
}
bool CcSrtNode::IsLight() {
    CC_PROBE(SrtIsLight);
    return false;
}
void CcSrtNode::SetVampireMode(CC_VAMPIREMODE m, bool recurse) {  // 0x1000fd40
    CC_PROBE(SrtSetVampireMode);
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->SetVampireMode(m, true);
}
void CcSrtNode::SetObjectID(unsigned id, bool recurse) {  // 0x1000fe30
    CC_PROBE(SrtSetObjectID);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetObjectID(id, recurse);
}
void CcSrtNode::SetAmbience(CcColorInt col, bool recurse) {  // 0x1000fe60
    CC_PROBE(SrtSetAmbience);
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetAmbience(col, recurse);
}
void CcSrtNode::NewParent(CcSrtNode*) { CC_PROBE(SrtNewParent); }  // 0x100101f0

// 0x1000feb0. NewParent is told the current parent first (not p), then 0
// when the node leaves it.
void CcSrtNode::LinkAsChildOf(CcSrtNode* p) {
    CC_PROBE(SrtLinkAsChildOf);
    NewParent(parent);
    UnlinkFromParent();
    if (p == this) return;
    parent = p;
    if (!p) return;
    next = p->child;
    if (next) next->prev = this;
    prev = nullptr;
    parent->child = this;
}
// 0x1000ff50. Not inlined: the destructors end with it, and the stores it
// makes must not be dropped before the memory is freed.
__attribute__((noinline)) void CcSrtNode::UnlinkFromHierarchy() {
    CC_PROBE(SrtUnlinkFromHierarchy);
    while (CcSrtNode* c = child) c->SetParent(parent);
    UnlinkFromParent();
}
// 0x100100f0
void CcSrtNode::UnlinkFromParent() {
    CC_PROBE(SrtUnlinkFromParent);
    if (parent) {
        NewParent(nullptr);
        if (next) next->prev = prev;
        if (prev) prev->next = next;
        else parent->child = next;
        parent = nullptr;
    }
    next = nullptr;
    prev = nullptr;
}
// 0x10010140: SetParent(0) on each child.
void CcSrtNode::UnlinkFromChildren() {
    CC_PROBE(SrtUnlinkFromChildren);
    while (CcSrtNode* c = child) c->SetParent(nullptr);
}

// ---- CcNamedSrtNode (0x100) ----------------------------------------------------------------

CcNamedSrtNode::CcNamedSrtNode() {  // 0x10010200
    CC_PROBE(NamedCtor);
    new (name_raw) CcName;
}
CcNamedSrtNode::CcNamedSrtNode(const CcNamedSrtNode& b) : CcSrtNode(b) {  // 0x1000aae0
    CC_PROBE(NamedCopyCtor);
    movn(name_raw, b.name_raw, 2);
}
CcNamedSrtNode::~CcNamedSrtNode() {  // 0x10010280
    CC_PROBE(NamedDtor);
    name().~CcName();
}
CcNamedSrtNode& CcNamedSrtNode::operator=(CcNamedSrtNode& b) {  // 0x1000ac00
    CC_PROBE(NamedAssign);
    CcSrtNode::operator=(b);
    name() = b.name();
    return *this;
}
CcBlueprint* CcNamedSrtNode::GetBlueprint() {  // 0x10010430
    CC_PROBE(NamedGetBlueprint);
    return nullptr;
}
// 0x10010440 (children taken as named nodes)
CcNamedSrtNode* CcNamedSrtNode::GetByName(char* s) {
    CC_PROBE(NamedGetByName);
    if (name().CmpName(s)) return this;
    for (CcSrtNode* c = child; c; c = c->next)
        if (CcNamedSrtNode* r = static_cast<CcNamedSrtNode*>(c)->GetByName(s)) return r;
    return nullptr;
}
// 0x10010480: runs ~CcName on the whole subtree's names.
void CcNamedSrtNode::ClearNames() {
    CC_PROBE(NamedClearNames);
    name().~CcName();
    for (CcSrtNode* c = child; c; c = c->next) static_cast<CcNamedSrtNode*>(c)->ClearNames();
}

// ---- CcNull (0x118) -----------------------------------------------------------------------

CcNull::CcNull() {  // 0x100104b0
    CC_PROBE(NullCtor);
    entity = nullptr;
    ResetMembers();
}
CcNull::CcNull(const CcNull& b) : CcNamedSrtNode(b) {  // 0x1000e850
    CC_PROBE(NullCopyCtor);
    movn(&entity, &b.entity, 6);
}
// 0x10010570
CcNull::~CcNull() {
    CC_PROBE(NullDtor);
    DetachFromRoom();
    if (blueprint) pux::cc::vdelete(blueprint);
    ::operator delete(user_data);
    if (auto* e = static_cast<LoadedEntity*>(entity)) {
        unlink(e);
        ::operator delete(e);
    }
}
CcNull& CcNull::operator=(CcNull& b) {  // 0x1000eaf0
    CC_PROBE(NullAssign);
    CcNamedSrtNode::operator=(b);
    movn(&entity, &b.entity, 6);
    return *this;
}
// 0x100107a0: the hierarchy links, hashes, room, name pointers, blueprint and
// user data are forgotten (nothing is freed); the rotation mode becomes 1.
void CcNull::ResetMembers() {
    CC_PROBE(NullResetMembers);
    room = nullptr;
    rot_mode = 1;
    name().Clear();
    world_hash = rel_hash = parent_hash = 0;
    parent = next = prev = child = nullptr;
    blueprint = nullptr;
    user_size = 0;
    user_data = nullptr;
}
void CcNull::DetachFromRoom() {  // 0x10010a40
    CC_PROBE(NullDetachFromRoom);
    if (!room) return;
    if (room_next) room_next->room_prev = room_prev;
    if (room_prev) room_prev->room_next = room_next;
    else first_null(room) = room_next;
    room = nullptr;
}
int CcNull::AttachToRoom(CcRoom* r) {  // 0x100109b0: at the head of the room's list
    CC_PROBE(NullAttachToRoom);
    if (blueprint) return 0;
    DetachFromRoom();
    room_prev = nullptr;
    room = r;
    room_next = first_null(r);
    if (room_next) room_next->room_prev = this;
    first_null(r) = this;
    return 1;
}
void CcNull::SetRoom(CcRoom* r, bool recurse) {  // 0x10010b00
    CC_PROBE(NullSetRoom);
    if (r && room != r && !blueprint) {
        DetachFromRoom();
        room = r;
        room_prev = nullptr;
        room_next = first_null(r);
        if (room_next) room_next->room_prev = this;
        first_null(r) = this;
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->SetRoom(r, true);
}
void CcNull::Hide(bool recurse) { CcSrtNode::Hide(recurse); }
void CcNull::Unhide(bool recurse) { CcSrtNode::Unhide(recurse); }
// 0x10010f20: a new CcLoadedNull (inlined) for this null at the head of the
// scene's list, replacing (and deleting) the null's previous one.
void CcNull::CreateLoadedEntity(CcLoadedScene* s, int ref) {
    CC_PROBE(NullCreateLoadedEntity);
    auto* e = static_cast<LoadedEntity*>(::operator new(sizeof(LoadedEntity)));
    if (!e) return;
    e->next = nullptr;
    e->prev = nullptr;
    e->head = nullptr;
    e->owner = nullptr;
    e->object = nullptr;
    e->reference = ref;
    e->owner = &entity;
    if (auto* old = static_cast<LoadedEntity*>(entity)) {
        unlink(old);
        ::operator delete(old);
    }
    *e->owner = e;
    auto** head = reinterpret_cast<LoadedEntity**>(reinterpret_cast<char*>(s) + 0x1c);
    e->object = name_raw;
    e->head = head;
    e->next = *head;
    if (e->next) e->next->prev = e;
    e->prev = nullptr;
    *head = e;
}
// 0x10010fd0. The copy gets a blueprint in this null's room's world (the
// room must be set), the name plus suffix, and with a parent, this null's
// local transform under it; children are duplicated under the copy.
CcSrtNode* CcNull::Duplicate(CcSrtNode* p, bool recurse, char* suffix) {
    CC_PROBE(NullDuplicate);
    CcNull* n = new CcNull;
    movn(n->axis_raw, axis_raw, 4);
    n->unknown_f0 = unknown_f0;
    movn(&n->rot, &rot, 11);
    movn(&n->relative, &relative, 14);
    movn(&n->pos, &pos, 3);
    movn(&n->quat, &quat, 4);
    n->rot_mode = rot_mode;
    mov32(&n->scale, &scale);
    movn(&n->world, &world, 14);
    n->name() = name();
    if (n->name().GetName() && suffix) {
        char buf[256];
        sprintf(buf, "%s%s", n->name().GetName(), suffix);
        n->name().SetName(buf);
    }
    n->entity = nullptr;
    if (user_size) {
        n->user_size = user_size;
        n->user_data = ::operator new(user_size);
        memcpy(n->user_data, user_data, user_size);
    }
    CcWorld* const w = world_of(room);
    if (!n->room) {
        void* m = ::operator new(0x20);
        n->blueprint = m ? static_cast<CcBlueprint*>(cc_blueprint_ctor(m, n, w)) : nullptr;
    }
    if (!n->blueprint) {
        CcRoom* const r = room;
        n->DetachFromRoom();
        n->room = r;
        n->room_prev = nullptr;
        n->room_next = first_null(r);
        if (n->room_next) n->room_next->room_prev = n;
        first_null(r) = n;
    }
    if (p) {
        n->SetParent(p);
        movn(&n->pos, &pos, 3);
        movn(&n->rot, &rot, 11);
    }
    if (recurse)
        for (CcSrtNode* c = child; c; c = c->next) c->Duplicate(n, recurse, suffix);
    return n;
}
bool CcNull::IsNull() {  // 0x1000f040
    CC_PROBE(NullIsNull);
    return true;
}
CcBlueprint* CcNull::GetBlueprint() {  // 0x10010c00
    CC_PROBE(NullGetBlueprint);
    return blueprint;
}
// 0x100107f0: a null without a blueprint moves into a new CcNull in room r
// (this one is left reset); one with a blueprint is cloned.
CcNull* CcNull::AddToRoom(CcRoom* r) {
    CC_PROBE(NullAddToRoom);
    if (blueprint) return Clone(r);
    CcNull* n = new CcNull;
    static_cast<CcSrtNode&>(*n) = *this;
    n->name() = name();
    movn(&n->entity, &entity, 6);
    n->AttachToRoom(r);
    ResetMembers();
    return n;
}
// 0x10010bb0: only for a null outside rooms.
CcBlueprint* CcNull::MakeBlueprint(CcWorld* w) {
    CC_PROBE(NullMakeBlueprint);
    if (room) return nullptr;
    void* m = ::operator new(0x20);
    if (!m) {
        blueprint = nullptr;
        return nullptr;
    }
    blueprint = static_cast<CcBlueprint*>(cc_blueprint_ctor(m, this, w));
    return blueprint;
}
// 0x10010c10: a new null in room r with this one's world transform as its
// local one, its rotation settings, name and user data. The new null also
// gets the temporary's uninitialised relative and world SRTs (stack contents).
CcNull* CcNull::Clone(CcRoom* r) {
    CC_PROBE(NullClone);
    CcNull tmp;
    GetWorldRelation();
    movn(&tmp.pos, &world.t, 3);
    movn(&tmp.rot, &world, 11);
    movn(&tmp.quat, &quat, 4);
    movn(tmp.axis_raw, axis_raw, 4);
    tmp.rot_mode = rot_mode;
    mov32(&tmp.scale, &scale);
    tmp.name() = name();
    tmp.user_size = user_size;
    if (tmp.user_size) {
        tmp.user_data = ::operator new(tmp.user_size);
        memcpy(tmp.user_data, user_data, user_size);
    }
    CcNull* n;
    if (!tmp.blueprint) {
        n = new CcNull;
        static_cast<CcNamedSrtNode&>(*n) = tmp;
        movn(&n->entity, &tmp.entity, 6);
        n->AttachToRoom(r);
        tmp.ResetMembers();
    } else {
        n = tmp.Clone(r);
    }
    return n;
}
