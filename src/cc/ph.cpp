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
}

namespace {
struct OrigEnv {
    static int portal_type(CcObjPolygon* p) { return cc_portal_type(p); }
    static CcRoom* portal_room(CcObjPolygon* p) { return cc_portal_room(p); }
    static bool object_visible(CcObjPolygon* p) { return cc_object_visible(p); }
    static void world_relation(char* o) { cc_world_relation(o); }
    static long double current_radius(char* o) { return cc_current_radius(o); }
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
