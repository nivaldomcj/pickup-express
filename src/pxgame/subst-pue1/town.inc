// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/town.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 51 of PT-BR's 56.
// The town area's substitutes (src/game/town.h, content.h). Included by
// pxgame.cpp inside its anonymous namespace: closed here around the headers
// so that they are declared at namespace scope.
}  // namespace
#include "game/content.h"
namespace {
using namespace pux::pue1::game;

// ---- the AI graph and path finder ----
void* PUX_THISCALL s_0x40dd00(void* g, void* owner, int32_t n) { return aigraph_ctor_0x40dd00(g, owner, n); }
void PUX_THISCALL s_0x40dd70(void* g) { aigraph_free_0x40dd70(g); }
void PUX_THISCALL s_0x40de00(void* g, CcNull* n) { aigraph_add_0x40de00(g, n); }
CcNull* PUX_THISCALL s_0x40de20(void* g, int32_t i) { return aigraph_node_0x40de20(g, i); }
CcCoord3d* PUX_THISCALL s_0x40de40(void* g, int32_t i) { return aigraph_pos_0x40de40(g, i); }
void PUX_THISCALL s_0x40de60(void* g) { aigraph_alloc_0x40de60(g); }
void PUX_THISCALL s_0x40deb0(void* g, int32_t i, int32_t j) { aigraph_link_0x40deb0<long double>(g, i, j); }
void PUX_THISCALL s_0x40df60(void* g, int32_t s) { pathfinder_relax_0x40df60<long double>(g, s); }
bool PUX_THISCALL s_0x40e020(void* g) { return pathfinder_build_0x40e020<long double>(g); }
int32_t PUX_THISCALL s_0x40e170(void* g, int32_t i, int32_t j) { return pathfinder_next_0x40e170(g, i, j); }
int32_t PUX_THISCALL s_0x40e1b0(void* g, const CcCoord3d* p) { return pathfinder_nearest_0x40e1b0<long double>(g, p); }

// ---- the town ----
void* PUX_THISCALL s_0x42bfa0(void* t, Game* g, const char* n, const char* v) { return town_ctor_0x42bfa0(t, g, n, v); }
void* PUX_THISCALL s_0x42c4f0(void* t, u32 f) { return town_delete_0x42c4f0(t, f); }
void PUX_THISCALL s_0x42c510(void* t) { town_dtor_0x42c510(t); }
bool PUX_THISCALL s_0x42c5d0(void* t) { return town_load_0x42c5d0<long double>(t); }
void PUX_THISCALL s_0x42cb90(void* t) { obj_0x42cb90(t); }
void PUX_THISCALL s_0x42d220(void* t) { town_update_0x42d220<long double>(t); }
void PUX_THISCALL s_0x428a80(void* r, float a, float b, float c, float d) { rect_set_0x428a80(r, a, b, c, d); }
void PUX_THISCALL s_0x428aa0(void* r, float x, float y) { rect_scale_0x428aa0<long double>(r, x, y); }

// ---- markers and their loaders ----
void* PUX_THISCALL s_0x4300f0(void* m, u32 f) { return marker_delete_0x4300f0(m, f); }
float PUX_THISCALL s_0x42f650(void* m) { return marker_slot1_0x42f650(m); }
void* PUX_THISCALL s_0x4301b0(void* a, u32 f) { return animref_delete_0x4301b0(a, f); }
void* PUX_THISCALL s_0x430200(void* m, u32 f) { return spawnpoint_delete_0x430200(m, f); }
// 0x430250 is substituted by the entity area (spawn_distance); this port stays for town.h callers.
void* PUX_THISCALL s_0x430330(void* m, void* t, CcNull* n, const char* a, const char* d) { return pickuppoint_ctor_0x430330(m, t, n, a, d); }
void* PUX_THISCALL s_0x4303c0(void* m, u32 f) { return pickuppoint_delete_0x4303c0(m, f); }
void* PUX_THISCALL s_0x430510(void* m, void* t, CcNull* n, const char* a, const char* d) { return droppoint_ctor_0x430510(m, t, n, a, d); }
void* PUX_THISCALL s_0x430600(void* m, u32 f) { return droppoint_delete_0x430600(m, f); }
void PUX_THISCALL s_0x430620(void* m) { droppoint_dtor_0x430620(m); }
float* PUX_THISCALL s_0x430690(void* m, float* out) { return droppoint_pos_0x430690(m, out); }
void PUX_THISCALL s_0x4306f0(void* m) { droppoint_show_0x4306f0(m); }
void PUX_THISCALL s_0x430700(void* m) { droppoint_hide_0x430700(m); }
void PUX_THISCALL s_0x430710(void* m, float dt) { droppoint_animate_0x430710<long double>(m, dt); }
void* PUX_THISCALL s_0x430850(void* m, u32 f) { return aipoint_delete_0x430850(m, f); }
void* PUX_THISCALL s_0x4308a0(void* m, u32 f) { return fuelpoint_delete_0x4308a0(m, f); }
bool PUX_THISCALL s_0x42ebd0(void* t) { return town_markers_delivery_0x42ebd0<long double>(t); }
bool PUX_THISCALL s_0x42f660(void* t) { return town_markers_formula_0x42f660<long double>(t); }
bool PUX_THISCALL s_0x42fca0(void* t) { return town_markers_thunder_0x42fca0<long double>(t); }

// ---- content lists ----
// ---- content lists (content.h): substitutes ----
void PUX_THISCALL s_0x4240a0(Game* g) { towns_scan_0x4240a0(g); }
void PUX_THISCALL s_0x4242a0(Game* g) { vehicles_scan_0x4242a0(g); }
void PUX_THISCALL s_0x424430(Game* g) { packages_scan_0x424430(g); }
void* PUX_THISCALL s_0x431250(void* t, Game* g, const char* folder, const char* stem) { return vehicletype_ctor_0x431250(t, g, folder, stem); }
void* PUX_THISCALL s_0x431440(void* t, u32 flags) { return vehicletype_delete_0x431440(t, flags); }
void PUX_THISCALL s_0x431460(void* t) { vehicletype_dtor_0x431460(t); }
bool PUX_THISCALL s_0x431510(void* t) { return vehicletype_loaded_0x431510(t); }
bool PUX_THISCALL s_0x431520(void* t) { return vehicletype_load_0x431520(t); }
void* PUX_THISCALL s_0x4318c0(void* t, u32 id, void* spawn) { return vehicletype_create_0x4318c0(t, id, spawn); }
void* PUX_THISCALL s_0x4299f0(void* t, Game* g, const char* name) { return packagetype_ctor_0x4299f0(t, g, name); }
void* PUX_THISCALL s_0x429ad0(void* t, u32 flags) { return packagetype_delete_0x429ad0(t, flags); }
void PUX_THISCALL s_0x429af0(void* t) { packagetype_dtor_0x429af0(t); }
bool PUX_THISCALL s_0x429bb0(void* t) { return packagetype_load_0x429bb0(t); }
void* PUX_THISCALL s_0x429c70(void* t, u32 id, void* spot, void* pickup, void* drop) { return packagetype_spawn_0x429c70(t, id, spot, pickup, drop); }

const Entry kTable_town[] = {
    {0x40dd00, reinterpret_cast<void*>(&s_0x40dd00), "AI graph constructor"},
    {0x40dd70, reinterpret_cast<void*>(&s_0x40dd70), "AI graph free"},
    {0x40de00, reinterpret_cast<void*>(&s_0x40de00), "AI graph add node"},
    {0x40de20, reinterpret_cast<void*>(&s_0x40de20), "AI graph node"},
    {0x40de40, reinterpret_cast<void*>(&s_0x40de40), "AI graph node position"},
    {0x40de60, reinterpret_cast<void*>(&s_0x40de60), "AI graph arrays"},
    {0x40deb0, reinterpret_cast<void*>(&s_0x40deb0), "AI graph link"},
    {0x40df60, reinterpret_cast<void*>(&s_0x40df60), "path finder relax"},
    {0x40e020, reinterpret_cast<void*>(&s_0x40e020), "path finder build"},
    {0x40e170, reinterpret_cast<void*>(&s_0x40e170), "path finder next hop"},
    {0x40e1b0, reinterpret_cast<void*>(&s_0x40e1b0), "path finder nearest node"},
    {0x42bfa0, reinterpret_cast<void*>(&s_0x42bfa0), "town constructor"},
    {0x42c4f0, reinterpret_cast<void*>(&s_0x42c4f0), "town delete"},
    {0x42c510, reinterpret_cast<void*>(&s_0x42c510), "town destructor"},
    {0x42c5d0, reinterpret_cast<void*>(&s_0x42c5d0), "town scene load"},
    {0x42cb90, reinterpret_cast<void*>(&s_0x42cb90), "town scene unload"},
    {0x42d220, reinterpret_cast<void*>(&s_0x42d220), "town update"},
    {0x428a80, reinterpret_cast<void*>(&s_0x428a80), "rectangle set"},
    {0x428aa0, reinterpret_cast<void*>(&s_0x428aa0), "rectangle scale"},
    {0x4300f0, reinterpret_cast<void*>(&s_0x4300f0), "Marker delete"},
    {0x42f650, reinterpret_cast<void*>(&s_0x42f650), "Marker slot 1 (5.0)"},
    {0x4301b0, reinterpret_cast<void*>(&s_0x4301b0), "AnimRef delete"},
    {0x430200, reinterpret_cast<void*>(&s_0x430200), "SpawnPoint delete"},
    {0x430330, reinterpret_cast<void*>(&s_0x430330), "PickupPoint constructor"},
    {0x4303c0, reinterpret_cast<void*>(&s_0x4303c0), "PickupPoint delete"},
    {0x430510, reinterpret_cast<void*>(&s_0x430510), "DropPoint constructor"},
    {0x430600, reinterpret_cast<void*>(&s_0x430600), "DropPoint delete"},
    {0x430620, reinterpret_cast<void*>(&s_0x430620), "DropPoint destructor"},
    {0x430690, reinterpret_cast<void*>(&s_0x430690), "drop point: position"},
    {0x4306f0, reinterpret_cast<void*>(&s_0x4306f0), "drop point: show the arrow"},
    {0x430700, reinterpret_cast<void*>(&s_0x430700), "drop point: hide the arrow"},
    {0x430710, reinterpret_cast<void*>(&s_0x430710), "drop point: animate the arrow"},
    {0x430850, reinterpret_cast<void*>(&s_0x430850), "AiPoint delete"},
    {0x4308a0, reinterpret_cast<void*>(&s_0x4308a0), "FuelPoint delete"},
    {0x42ebd0, reinterpret_cast<void*>(&s_0x42ebd0), "Delivery Express markers"},
    {0x42f660, reinterpret_cast<void*>(&s_0x42f660), "Formula Express markers"},
    {0x42fca0, reinterpret_cast<void*>(&s_0x42fca0), "Thunder Race markers"},
    {0x4240a0, reinterpret_cast<void*>(&s_0x4240a0), "scan Towns"},
    {0x4242a0, reinterpret_cast<void*>(&s_0x4242a0), "scan Vehicles"},
    {0x424430, reinterpret_cast<void*>(&s_0x424430), "scan Packages"},
    {0x431250, reinterpret_cast<void*>(&s_0x431250), "VehicleType ctor"},
    {0x431440, reinterpret_cast<void*>(&s_0x431440), "VehicleType delete"},
    {0x431460, reinterpret_cast<void*>(&s_0x431460), "VehicleType dtor"},
    {0x431510, reinterpret_cast<void*>(&s_0x431510), "VehicleType loaded"},
    {0x431520, reinterpret_cast<void*>(&s_0x431520), "VehicleType load .vcfg"},
    {0x4318c0, reinterpret_cast<void*>(&s_0x4318c0), "VehicleType create car"},
    {0x4299f0, reinterpret_cast<void*>(&s_0x4299f0), "PackageType ctor"},
    {0x429ad0, reinterpret_cast<void*>(&s_0x429ad0), "PackageType delete"},
    {0x429af0, reinterpret_cast<void*>(&s_0x429af0), "PackageType dtor"},
    {0x429bb0, reinterpret_cast<void*>(&s_0x429bb0), "PackageType load"},
    {0x429c70, reinterpret_cast<void*>(&s_0x429c70), "PackageType spawn body"},
};
