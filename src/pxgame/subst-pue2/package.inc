// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/package.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 28 of PT-BR's 28.
// Packages, props and skid marks (src/game/package.h, skid.h): the
// substitutes, with the originals' conventions (thiscall; the x87 values in
// long double).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/package.h"
#include "game/skid.h"
namespace {

using X87 = long double;

int32_t PUX_THISCALL s_0x429a90(void* t) { return ptype_pickup_count_0x429a90<X87>(t); }
void* PUX_THISCALL s_0x429b90(void* t, int32_t n) { return ptype_pickup_nth_0x429b90<X87>(t, n); }
int32_t PUX_THISCALL s_0x429ca0(void* t) { return ptype_drop_count_0x429ca0<X87>(t); }
void* PUX_THISCALL s_0x429da0(void* t, int32_t n) { return ptype_drop_nth_0x429da0<X87>(t, n); }
void* PUX_THISCALL s_0x406600(Game* g, const char* name) { return delivery_new_package_0x406600<X87>(g, name); }
void* PUX_THISCALL s_0x429eb0(void* o, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop) {
    return package_ctor_0x429eb0(o, type, g, id, spot, pickup, drop);
}
void* PUX_THISCALL s_0x42a050(void* o, u32 flags) { return package_delete_0x42a050(o, flags); }
X87 PUX_THISCALL s_0x42a0d0(void* o) { return package_since_pickup_0x42a0d0<X87>(o); }
X87 PUX_THISCALL s_0x42a100(void* o) { return package_since_delivery_0x42a100<X87>(o); }
void PUX_THISCALL s_0x42a130(void* o) { package_update_0x42a130<X87>(o); }
void PUX_THISCALL s_0x42a5d0(void* o) { package_visual_0x42a5d0<X87>(o); }
void PUX_THISCALL s_0x42a730(void* o, void* msg) { package_message_0x42a730<X87>(o, msg); }
void PUX_THISCALL s_0x42a8c0(void* o, void* car) { package_collect_0x42a8c0(o, car); }
void PUX_THISCALL s_0x42a940(void* o) { package_detach_0x42a940(o); }
void* PUX_THISCALL s_0x42a9e0(void* o, void* type, Game* g, u32 id, void* spot) { return prop_ctor_0x42a9e0(o, type, g, id, spot); }
void* PUX_THISCALL s_0x42aac0(void* o, u32 flags) { return prop_delete_0x42aac0(o, flags); }
void PUX_THISCALL s_0x42ab30(void* o) { prop_update_0x42ab30<X87>(o); }
void PUX_THISCALL s_0x42ac80(void* o) { prop_visual_0x42ac80(o); }
void PUX_THISCALL s_0x42acf0(void* o, void* msg) { prop_message_0x42acf0(o, msg); }
void PUX_THISCALL s_0x42ad50(void* o) { prop_take_0x42ad50(o); }
void PUX_THISCALL s_0x42ad70(void* o) { prop_show_0x42ad70(o); }
void PUX_THISCALL s_0x430ff0(void* o) { skidseg_unlink_0x430ff0(o); }
void* PUX_THISCALL s_0x4307b0(void* o, void* level, float width, u32 colour) { return skid_ctor_0x4307b0<X87>(o, level, width, colour); }
void PUX_THISCALL s_0x430860(void* o, const void* p) { skid_add_0x430860<X87>(o, p); }
void PUX_THISCALL s_0x430880(void* o, const void* p, float w) { skid_paint_0x430880<X87>(o, p, w); }
void* PUX_THISCALL s_0x430d50(void* o, u32 flags) { return skidseg_delete_0x430d50(o, flags); }
void PUX_THISCALL s_0x430d70(void* o) { skid_end_0x430d70<X87>(o); }
void* PUX_THISCALL s_0x430e00(void* seg, void* mark, const void* p, float w) { return skidseg_ctor_0x430e00<X87>(seg, mark, p, w); }

#define PKG(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_package[] = {
    PKG(0x429a90, "package type: free pickup points"),
    PKG(0x429b90, "package type: n-th free pickup point"),
    PKG(0x429ca0, "package type: free drop points"),
    PKG(0x429da0, "package type: n-th free drop point"),
    PKG(0x406600, "delivery: new package"),
    PKG(0x429eb0, "PackageBody ctor"),
    PKG(0x42a050, "PackageBody dtor"),
    PKG(0x42a0d0, "PackageBody since pickup"),
    PKG(0x42a100, "PackageBody since delivery"),
    PKG(0x42a130, "PackageBody update"),
    PKG(0x42a5d0, "PackageBody visual"),
    PKG(0x42a730, "PackageBody message"),
    PKG(0x42a8c0, "PackageBody collect"),
    PKG(0x42a940, "PackageBody detach"),
    PKG(0x42a9e0, "AnimatedProp ctor"),
    PKG(0x42aac0, "AnimatedProp dtor"),
    PKG(0x42ab30, "AnimatedProp update"),
    PKG(0x42ac80, "AnimatedProp visual"),
    PKG(0x42acf0, "AnimatedProp message"),
    PKG(0x42ad50, "AnimatedProp take"),
    PKG(0x42ad70, "AnimatedProp show"),
    PKG(0x430ff0, "skid segment unlink"),
    PKG(0x4307b0, "skid mark ctor"),
    PKG(0x430860, "skid mark add"),
    PKG(0x430880, "skid mark point"),
    PKG(0x430d50, "skid segment delete"),
    PKG(0x430d70, "skid mark end"),
    PKG(0x430e00, "skid segment ctor"),
};
#undef PKG
