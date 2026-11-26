// Cc.dll's collision classes, exported with the original names (ph.h);
// arithmetic in ph_impl.h with 80-bit x87 values.
#include "ph.h"

#include "ph_impl.h"
#include "probe.h"

// The original's functions we call (imported from CcOrig.dll, defs/ccorig.def).
// Declared as free thiscall functions under their mangled names, so that
// GetCurrentRadius can return its unrounded ST(0) as long double.
extern "C" {
int __thiscall cc_portal_type(CcObjPolygon*) __asm__("?GetPortalType@CcObjPolygon@@QAE?AW4CC_PORTALTYPE@@XZ");
CcRoom* __thiscall cc_portal_room(CcObjPolygon*) __asm__("?GetPortalRoom@CcObjPolygon@@QAEPAVCcRoom@@XZ");
bool __thiscall cc_object_visible(CcObjPolygon*) __asm__("?GetObjectVisible@CcObjPolygon@@QAE_NXZ");
long double __thiscall cc_current_radius(char*) __asm__("?GetCurrentRadius@CcObject@@QAEMXZ");
bool __thiscall cc_world_relation(char*) __asm__("?GetWorldRelation@CcSrtNode@@QAE_NXZ");
// The PhCollided* pools (class operator new) and constructors.
void* __cdecl cc_new_poly_list(unsigned) __asm__("??2PhCollidedPolyList@@SAPAXI@Z");
void* __cdecl cc_new_room(unsigned) __asm__("??2PhCollidedRoom@@SAPAXI@Z");
void* __cdecl cc_new_poly(unsigned) __asm__("??2PhCollidedPoly@@SAPAXI@Z");
void* __thiscall cc_poly_list_ctor(void*) __asm__("??0PhCollidedPolyList@@QAE@XZ");
void* __thiscall cc_room_ctor(void*, CcRoom*, void**) __asm__("??0PhCollidedRoom@@QAE@PAVCcRoom@@AAPAV0@@Z");
void* __thiscall cc_poly_ctor(void*, void*) __asm__("??0PhCollidedPoly@@QAE@PAVPhCollidedPolyList@@@Z");
}

namespace {
struct OrigEnv {
    static int portal_type(CcObjPolygon* p) { return cc_portal_type(p); }
    static CcRoom* portal_room(CcObjPolygon* p) { return cc_portal_room(p); }
    static bool object_visible(CcObjPolygon* p) { return cc_object_visible(p); }
    static void world_relation(char* o) { cc_world_relation(o); }
    static long double current_radius(char* o) { return cc_current_radius(o); }
    // The original's inlined `new` checks for null; its pools never return it.
    static pux::cc::CollidedPolyList* new_poly_list() {
        return static_cast<pux::cc::CollidedPolyList*>(cc_poly_list_ctor(cc_new_poly_list(0x48)));
    }
    static pux::cc::CollidedRoom* new_room(CcRoom* r, pux::cc::CollidedRoom** head) {
        return static_cast<pux::cc::CollidedRoom*>(cc_room_ctor(cc_new_room(0x10), r, reinterpret_cast<void**>(head)));
    }
    static pux::cc::CollidedPoly* new_poly(pux::cc::CollidedPolyList* l) {
        return static_cast<pux::cc::CollidedPoly*>(cc_poly_ctor(cc_new_poly(0x8c), l));
    }
};
using C = pux::cc::Coll<long double, OrigEnv>;
}  // namespace

// ---- PhLine ---------------------------------------------------------------

PhLine::PhLine() : room(nullptr), follow(true), dynamic(true) { CC_PROBE(LineCtor); }
PhLine& PhLine::operator=(const PhLine& b) {
    CC_PROBE(LineAssign);
    return pux::cc::copy_dwords(*this, b);
}
bool PhLine::GetBspCollision() {
    CC_PROBE(LineBspCollision);
    return C::get_bsp_collision(*this);
}
CcRoom* PhLine::GetPortalBspCollision() {
    CC_PROBE(LinePortalBspCollision);
    return C::get_portal_bsp_collision(*this);
}
bool PhLine::TraceBspNode(CcBspNode* node, float t0, float t1) {
    CC_PROBE(LineTraceBspNode);
    return C::trace(*this, C::node(node), t0, t1);
}

// ---- PhSphere -------------------------------------------------------------

PhSphere::PhSphere() : polys(nullptr), rooms(nullptr), room(nullptr), follow(true), dynamic(true) {
    CC_PROBE(SphereCtor);
}
// Fields are moved as integers (pux::cc::mov32), as the original does; a
// float assignment would go through the x87 and quieten signalling NaNs.
PhSphere::PhSphere(const PhSphere& b) : polys(b.polys), rooms(b.rooms), srt(b.srt), room(b.room) {
    CC_PROBE(SphereCopyCtor);
    pux::cc::mov32(&pen, &b.pen);
    pux::cc::mov96(&dir, &b.dir);
    pux::cc::mov96(&center, &b.center);
    pux::cc::mov32(&radius, &b.radius);
    follow = b.follow;
    dynamic = b.dynamic;
}
// The stores after the deletes are kept with volatile writes: the compiler
// may drop stores into an object whose lifetime ends.
PhSphere::~PhSphere() {
    CC_PROBE(SphereDtor);
    PhSphere* volatile self = this;
    if (polys) pux::cc::vdelete(polys), self->polys = nullptr;
    if (rooms) pux::cc::vdelete(rooms), self->rooms = nullptr;
}
PhSphere& PhSphere::operator=(PhSphere& b) {
    CC_PROBE(SphereAssign);
    polys = nullptr;
    rooms = nullptr;
    pux::cc::mov96(&center, &b.center);
    pux::cc::mov32(&radius, &b.radius);
    room = b.room;
    follow = b.follow;
    dynamic = b.dynamic;
    return *this;
}
bool PhSphere::GetCollision(PhSphere& b) {
    CC_PROBE(SphereSphere);
    return C::sphere_sphere(*this, b);
}
bool PhSphere::GetCollision(CcCoord3d& v0, CcCoord3d& v1, CcCoord3d& v2, CcCoord3d& n) {
    CC_PROBE(SphereTriangle);
    return C::sphere_tri(*this, v0, v1, v2, n);
}
bool PhSphere::GetCollision(PhLine& l) {
    CC_PROBE(SphereLine);
    return C::sphere_line(*this, l);
}
bool PhSphere::GetCollision(PhOBB& b) {
    CC_PROBE(SphereObb);
    return C::sphere_obb(*this, reinterpret_cast<pux::cc::ObbView&>(b));
}
bool PhSphere::GetCollisionAndFree(PhOBB& b, CcCoord3d& v) {
    CC_PROBE(SphereObbFree);
    return C::sphere_obb_free(*this, reinterpret_cast<pux::cc::ObbView&>(b), v);
}
bool PhSphere::GetBspCollision() {
    CC_PROBE(SphereBspCollision);
    return C::sphere_bsp(*this);
}
PhCollidedPolyList* PhSphere::GetPolyList() {
    CC_PROBE(SpherePolyList);
    return reinterpret_cast<PhCollidedPolyList*>(polys);
}
bool PhSphere::TraceBspNode(CcBspNode* node) {
    CC_PROBE(SphereTraceBspNode);
    return C::sphere_trace(*this, C::node(node));
}

// ---- PhOBB ----------------------------------------------------------------

namespace {
pux::cc::ObbView& view(PhOBB* b) { return *reinterpret_cast<pux::cc::ObbView*>(b); }
}  // namespace

PhOBB::PhOBB() : polys(nullptr), rooms(nullptr), room(nullptr), follow(true), dynamic(true) { CC_PROBE(ObbCtor); }
PhOBB::PhOBB(const PhOBB& b) : polys(b.polys), rooms(b.rooms), srt(b.srt), room(b.room) {
    CC_PROBE(ObbCopyCtor);
    pux::cc::mov32(&pen, &b.pen);
    pux::cc::mov96(&dir, &b.dir);
    for (int i = 0; i < 11; ++i) pux::cc::mov32(rows + i, b.rows + i);
    pux::cc::mov96(&ext, &b.ext);
    pux::cc::mov96(&center, &b.center);
    follow = b.follow;
    dynamic = b.dynamic;
}
PhOBB::~PhOBB() {
    CC_PROBE(ObbDtor);
    PhOBB* volatile self = this;
    if (polys) pux::cc::vdelete(polys), self->polys = nullptr;
    if (rooms) pux::cc::vdelete(rooms), self->rooms = nullptr;
}
PhOBB& PhOBB::operator=(PhOBB& b) {
    CC_PROBE(ObbAssign);
    polys = nullptr;
    rooms = nullptr;
    dynamic = b.dynamic;
    follow = b.follow;
    pux::cc::mov96(&center, &b.center);
    room = b.room;
    for (int i = 0; i < 11; ++i) pux::cc::mov32(rows + i, b.rows + i);
    pux::cc::mov96(&ext, &b.ext);
    return *this;
}
void PhOBB::ClearPolyList() {
    CC_PROBE(ObbClearPolyList);
    if (polys) pux::cc::vdelete(polys), polys = nullptr;
}
bool PhOBB::GetBspCollision() {
    CC_PROBE(ObbBspCollision);
    return C::obb_bsp(view(this));
}
bool PhOBB::GetCollision(PhLine& l, bool clip) {
    CC_PROBE(ObbLine);
    return C::obb_line(view(this), l, clip);
}
bool PhOBB::GetCollision(PhOBB& b) {
    CC_PROBE(ObbObb);
    return C::obb_obb(view(this), view(&b));
}
bool PhOBB::GetRoughCollision(PhOBB& b) {
    CC_PROBE(ObbRough);
    return C::obb_rough(view(this), view(&b));
}
bool PhOBB::GetCollisionAndFree(PhOBB& b, CcCoord3d& v) {
    CC_PROBE(ObbObbFree);
    return C::obb_obb_free(view(this), view(&b), v);
}
PhCollidedPolyList* PhOBB::GetPolyList() {
    CC_PROBE(ObbPolyList);
    return reinterpret_cast<PhCollidedPolyList*>(polys);
}
bool PhOBB::TraceBspNode(CcBspNode* node) {
    CC_PROBE(ObbTraceBspNode);
    return C::obb_trace(view(this), C::node(node));
}
