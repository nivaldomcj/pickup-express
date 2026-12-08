// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/package.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 28 of PT-BR's 28.
// Packages, props and skid marks (src/game/package.h, skid.h): the
// substitutes, with the originals' conventions (thiscall; the x87 values in
// long double).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/package.h"
#include "game/skid.h"
namespace {

using X87 = long double;

int32_t PUX_THISCALL s_0x429cc0(void* t) { return ptype_pickup_count_0x429cc0<X87>(t); }
void* PUX_THISCALL s_0x429dd0(void* t, int32_t n) { return ptype_pickup_nth_0x429dd0<X87>(t, n); }
int32_t PUX_THISCALL s_0x429ee0(void* t) { return ptype_drop_count_0x429ee0<X87>(t); }
void* PUX_THISCALL s_0x429ff0(void* t, int32_t n) { return ptype_drop_nth_0x429ff0<X87>(t, n); }
void* PUX_THISCALL s_0x4066a0(Game* g, const char* name) { return delivery_new_package_0x4066a0<X87>(g, name); }
void* PUX_THISCALL s_0x42a100(void* o, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop) {
    return package_ctor_0x42a100(o, type, g, id, spot, pickup, drop);
}
void* PUX_THISCALL s_0x42a2a0(void* o, u32 flags) { return package_delete_0x42a2a0(o, flags); }
X87 PUX_THISCALL s_0x42a320(void* o) { return package_since_pickup_0x42a320<X87>(o); }
X87 PUX_THISCALL s_0x42a350(void* o) { return package_since_delivery_0x42a350<X87>(o); }
void PUX_THISCALL s_0x42a380(void* o) { package_update_0x42a380<X87>(o); }
void PUX_THISCALL s_0x42a820(void* o) { package_visual_0x42a820<X87>(o); }
void PUX_THISCALL s_0x42a970(void* o, void* msg) { package_message_0x42a970<X87>(o, msg); }
void PUX_THISCALL s_0x42ab00(void* o, void* car) { package_collect_0x42ab00(o, car); }
void PUX_THISCALL s_0x42ab80(void* o) { package_detach_0x42ab80(o); }
void* PUX_THISCALL s_0x42ac20(void* o, void* type, Game* g, u32 id, void* spot) { return prop_ctor_0x42ac20(o, type, g, id, spot); }
void* PUX_THISCALL s_0x42ad00(void* o, u32 flags) { return prop_delete_0x42ad00(o, flags); }
void PUX_THISCALL s_0x42ad70(void* o) { prop_update_0x42ad70<X87>(o); }
void PUX_THISCALL s_0x42aeb0(void* o) { prop_visual_0x42aeb0(o); }
void PUX_THISCALL s_0x42af20(void* o, void* msg) { prop_message_0x42af20(o, msg); }
void PUX_THISCALL s_0x42af80(void* o) { prop_take_0x42af80(o); }
void PUX_THISCALL s_0x42afa0(void* o) { prop_show_0x42afa0(o); }
void PUX_THISCALL s_0x431130(void* o) { skidseg_unlink_0x431130(o); }
void* PUX_THISCALL s_0x4308f0(void* o, void* level, float width, u32 colour) { return skid_ctor_0x4308f0<X87>(o, level, width, colour); }
void PUX_THISCALL s_0x4309a0(void* o, const void* p) { skid_add_0x4309a0<X87>(o, p); }
void PUX_THISCALL s_0x4309c0(void* o, const void* p, float w) { skid_paint_0x4309c0<X87>(o, p, w); }
void* PUX_THISCALL s_0x430e90(void* o, u32 flags) { return skidseg_delete_0x430e90(o, flags); }
void PUX_THISCALL s_0x430eb0(void* o) { skid_end_0x430eb0<X87>(o); }
void* PUX_THISCALL s_0x430f30(void* seg, void* mark, const void* p, float w) { return skidseg_ctor_0x430f30<X87>(seg, mark, p, w); }

#define PKG(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_package[] = {
    PKG(0x429cc0, "package type: free pickup points"),
    PKG(0x429dd0, "package type: n-th free pickup point"),
    PKG(0x429ee0, "package type: free drop points"),
    PKG(0x429ff0, "package type: n-th free drop point"),
    PKG(0x4066a0, "delivery: new package"),
    PKG(0x42a100, "PackageBody ctor"),
    PKG(0x42a2a0, "PackageBody dtor"),
    PKG(0x42a320, "PackageBody since pickup"),
    PKG(0x42a350, "PackageBody since delivery"),
    PKG(0x42a380, "PackageBody update"),
    PKG(0x42a820, "PackageBody visual"),
    PKG(0x42a970, "PackageBody message"),
    PKG(0x42ab00, "PackageBody collect"),
    PKG(0x42ab80, "PackageBody detach"),
    PKG(0x42ac20, "AnimatedProp ctor"),
    PKG(0x42ad00, "AnimatedProp dtor"),
    PKG(0x42ad70, "AnimatedProp update"),
    PKG(0x42aeb0, "AnimatedProp visual"),
    PKG(0x42af20, "AnimatedProp message"),
    PKG(0x42af80, "AnimatedProp take"),
    PKG(0x42afa0, "AnimatedProp show"),
    PKG(0x431130, "skid segment unlink"),
    PKG(0x4308f0, "skid mark ctor"),
    PKG(0x4309a0, "skid mark add"),
    PKG(0x4309c0, "skid mark point"),
    PKG(0x430e90, "skid segment delete"),
    PKG(0x430eb0, "skid mark end"),
    PKG(0x430f30, "skid segment ctor"),
};
#undef PKG
