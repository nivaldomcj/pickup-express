// Packages, props and skid marks (src/game/package.h, skid.h): the
// substitutes, with the originals' conventions (thiscall; the x87 values in
// long double).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/package.h"
#include "game/skid.h"
namespace {

using X87 = long double;

int32_t PUX_THISCALL s_0x42aa20(void* t) { return ptype_pickup_count_0x42aa20<X87>(t); }
void* PUX_THISCALL s_0x42ab20(void* t, int32_t n) { return ptype_pickup_nth_0x42ab20<X87>(t, n); }
int32_t PUX_THISCALL s_0x42ac30(void* t) { return ptype_drop_count_0x42ac30<X87>(t); }
void* PUX_THISCALL s_0x42ad30(void* t, int32_t n) { return ptype_drop_nth_0x42ad30<X87>(t, n); }
void* PUX_THISCALL s_0x406600(Game* g, const char* name) { return delivery_new_package_0x406600<X87>(g, name); }
void* PUX_THISCALL s_0x42ae40(void* o, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop) {
    return package_ctor_0x42ae40(o, type, g, id, spot, pickup, drop);
}
void* PUX_THISCALL s_0x42afe0(void* o, u32 flags) { return package_delete_0x42afe0(o, flags); }
X87 PUX_THISCALL s_0x42b060(void* o) { return package_since_pickup_0x42b060<X87>(o); }
X87 PUX_THISCALL s_0x42b090(void* o) { return package_since_delivery_0x42b090<X87>(o); }
void PUX_THISCALL s_0x42b0c0(void* o) { package_update_0x42b0c0<X87>(o); }
void PUX_THISCALL s_0x42b560(void* o) { package_visual_0x42b560<X87>(o); }
void PUX_THISCALL s_0x42b6c0(void* o, void* msg) { package_message_0x42b6c0<X87>(o, msg); }
void PUX_THISCALL s_0x42b850(void* o, void* car) { package_collect_0x42b850(o, car); }
void PUX_THISCALL s_0x42b8d0(void* o) { package_detach_0x42b8d0(o); }
void* PUX_THISCALL s_0x42b970(void* o, void* type, Game* g, u32 id, void* spot) { return prop_ctor_0x42b970(o, type, g, id, spot); }
void* PUX_THISCALL s_0x42ba50(void* o, u32 flags) { return prop_delete_0x42ba50(o, flags); }
void PUX_THISCALL s_0x42bac0(void* o) { prop_update_0x42bac0<X87>(o); }
void PUX_THISCALL s_0x42bc10(void* o) { prop_visual_0x42bc10(o); }
void PUX_THISCALL s_0x42bc80(void* o, void* msg) { prop_message_0x42bc80(o, msg); }
void PUX_THISCALL s_0x42bce0(void* o) { prop_take_0x42bce0(o); }
void PUX_THISCALL s_0x42bd00(void* o) { prop_show_0x42bd00(o); }
void PUX_THISCALL s_0x432540(void* o) { skidseg_unlink_0x432540(o); }
void* PUX_THISCALL s_0x431ce0(void* o, void* level, float width, u32 colour) { return skid_ctor_0x431ce0<X87>(o, level, width, colour); }
void PUX_THISCALL s_0x431d90(void* o, const void* p) { skid_add_0x431d90<X87>(o, p); }
void PUX_THISCALL s_0x431db0(void* o, const void* p, float w) { skid_paint_0x431db0<X87>(o, p, w); }
void* PUX_THISCALL s_0x432280(void* o, u32 flags) { return skidseg_delete_0x432280(o, flags); }
void PUX_THISCALL s_0x4322a0(void* o) { skid_end_0x4322a0<X87>(o); }
void* PUX_THISCALL s_0x432350(void* seg, void* mark, const void* p, float w) { return skidseg_ctor_0x432350<X87>(seg, mark, p, w); }

#define PKG(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_package[] = {
    PKG(0x42aa20, "package type: free pickup points"),
    PKG(0x42ab20, "package type: n-th free pickup point"),
    PKG(0x42ac30, "package type: free drop points"),
    PKG(0x42ad30, "package type: n-th free drop point"),
    PKG(0x406600, "delivery: new package"),
    PKG(0x42ae40, "PackageBody ctor"),
    PKG(0x42afe0, "PackageBody dtor"),
    PKG(0x42b060, "PackageBody since pickup"),
    PKG(0x42b090, "PackageBody since delivery"),
    PKG(0x42b0c0, "PackageBody update"),
    PKG(0x42b560, "PackageBody visual"),
    PKG(0x42b6c0, "PackageBody message"),
    PKG(0x42b850, "PackageBody collect"),
    PKG(0x42b8d0, "PackageBody detach"),
    PKG(0x42b970, "AnimatedProp ctor"),
    PKG(0x42ba50, "AnimatedProp dtor"),
    PKG(0x42bac0, "AnimatedProp update"),
    PKG(0x42bc10, "AnimatedProp visual"),
    PKG(0x42bc80, "AnimatedProp message"),
    PKG(0x42bce0, "AnimatedProp take"),
    PKG(0x42bd00, "AnimatedProp show"),
    PKG(0x432540, "skid segment unlink"),
    PKG(0x431ce0, "skid mark ctor"),
    PKG(0x431d90, "skid mark add"),
    PKG(0x431db0, "skid mark point"),
    PKG(0x432280, "skid segment delete"),
    PKG(0x4322a0, "skid mark end"),
    PKG(0x432350, "skid segment ctor"),
};
#undef PKG
