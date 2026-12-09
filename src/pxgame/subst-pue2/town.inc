// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/town.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 52 of PT-BR's 56.
// The town area's substitutes (src/game/town.h, content.h). Included by
// pxgame.cpp inside its anonymous namespace: closed here around the headers
// so that they are declared at namespace scope.
}  // namespace
#include "game/content.h"
namespace {
using namespace pux::pue2::game;

// ---- the AI graph and path finder ----
void* PUX_THISCALL s_0x40dbc0(void* g, void* owner, int32_t n) { return aigraph_ctor_0x40dbc0(g, owner, n); }
void PUX_THISCALL s_0x40dc30(void* g) { aigraph_free_0x40dc30(g); }
void PUX_THISCALL s_0x40dcb0(void* g, CcNull* n) { aigraph_add_0x40dcb0(g, n); }
CcNull* PUX_THISCALL s_0x40dcd0(void* g, int32_t i) { return aigraph_node_0x40dcd0(g, i); }
CcCoord3d* PUX_THISCALL s_0x40dcf0(void* g, int32_t i) { return aigraph_pos_0x40dcf0(g, i); }
void PUX_THISCALL s_0x40dd10(void* g) { aigraph_alloc_0x40dd10(g); }
void PUX_THISCALL s_0x40dd60(void* g, int32_t i, int32_t j) { aigraph_link_0x40dd60<long double>(g, i, j); }
void PUX_THISCALL s_0x40de10(void* g, int32_t s) { pathfinder_relax_0x40de10<long double>(g, s); }
bool PUX_THISCALL s_0x40ded0(void* g) { return pathfinder_build_0x40ded0<long double>(g); }
int32_t PUX_THISCALL s_0x40e020(void* g, int32_t i, int32_t j) { return pathfinder_next_0x40e020(g, i, j); }
int32_t PUX_THISCALL s_0x40e060(void* g, const CcCoord3d* p) { return pathfinder_nearest_0x40e060<long double>(g, p); }

// ---- the town ----
void* PUX_THISCALL s_0x42bd20(void* t, Game* g, const char* n, const char* v) { return town_ctor_0x42bd20(t, g, n, v); }
void* PUX_THISCALL s_0x42c270(void* t, u32 f) { return town_delete_0x42c270(t, f); }
void PUX_THISCALL s_0x42c290(void* t) { town_dtor_0x42c290(t); }
bool PUX_THISCALL s_0x42c350(void* t) { return town_load_0x42c350<long double>(t); }
void PUX_THISCALL s_0x42c920(void* t) { obj_0x42c920(t); }
void PUX_THISCALL s_0x42cfc0(void* t) { town_update_0x42cfc0<long double>(t); }
bool PUX_THISCALL s_0x423dc0(Game* g) { return game_load_town_0x423dc0<long double>(g); }
void PUX_THISCALL s_0x428850(void* r, float a, float b, float c, float d) { rect_set_0x428850(r, a, b, c, d); }
void PUX_THISCALL s_0x428870(void* r, float x, float y) { rect_scale_0x428870<long double>(r, x, y); }

// ---- markers and their loaders ----
void* PUX_THISCALL s_0x42fff0(void* m, u32 f) { return marker_delete_0x42fff0(m, f); }
float PUX_THISCALL s_0x42f550(void* m) { return marker_slot1_0x42f550(m); }
void* PUX_THISCALL s_0x4300b0(void* a, u32 f) { return animref_delete_0x4300b0(a, f); }
void* PUX_THISCALL s_0x430100(void* m, u32 f) { return spawnpoint_delete_0x430100(m, f); }
// 0x430150 is substituted by the entity area (spawn_distance); this port stays for town.h callers.
void* PUX_THISCALL s_0x430230(void* m, void* t, CcNull* n, const char* a, const char* d) { return pickuppoint_ctor_0x430230(m, t, n, a, d); }
void* PUX_THISCALL s_0x4302c0(void* m, u32 f) { return pickuppoint_delete_0x4302c0(m, f); }
void* PUX_THISCALL s_0x4303f0(void* m, void* t, CcNull* n, const char* a, const char* d) { return droppoint_ctor_0x4303f0(m, t, n, a, d); }
void* PUX_THISCALL s_0x4304e0(void* m, u32 f) { return droppoint_delete_0x4304e0(m, f); }
void PUX_THISCALL s_0x430500(void* m) { droppoint_dtor_0x430500(m); }
float* PUX_THISCALL s_0x430570(void* m, float* out) { return droppoint_pos_0x430570(m, out); }
void PUX_THISCALL s_0x4305d0(void* m) { droppoint_show_0x4305d0(m); }
void PUX_THISCALL s_0x4305e0(void* m) { droppoint_hide_0x4305e0(m); }
void PUX_THISCALL s_0x4305f0(void* m, float dt) { droppoint_animate_0x4305f0<long double>(m, dt); }
void* PUX_THISCALL s_0x430710(void* m, u32 f) { return aipoint_delete_0x430710(m, f); }
void* PUX_THISCALL s_0x430760(void* m, u32 f) { return fuelpoint_delete_0x430760(m, f); }
bool PUX_THISCALL s_0x42e980(void* t) { return town_markers_delivery_0x42e980<long double>(t); }
bool PUX_THISCALL s_0x42f560(void* t) { return town_markers_formula_0x42f560<long double>(t); }
bool PUX_THISCALL s_0x42fb90(void* t) { return town_markers_thunder_0x42fb90<long double>(t); }

// ---- content lists ----
// ---- content lists (content.h): substitutes ----
void PUX_THISCALL s_0x423e60(Game* g) { towns_scan_0x423e60(g); }
void PUX_THISCALL s_0x424030(Game* g) { vehicles_scan_0x424030(g); }
void PUX_THISCALL s_0x4241b0(Game* g) { packages_scan_0x4241b0(g); }
void* PUX_THISCALL s_0x431110(void* t, Game* g, const char* folder, const char* stem) { return vehicletype_ctor_0x431110(t, g, folder, stem); }
void* PUX_THISCALL s_0x431300(void* t, u32 flags) { return vehicletype_delete_0x431300(t, flags); }
void PUX_THISCALL s_0x431320(void* t) { vehicletype_dtor_0x431320(t); }
bool PUX_THISCALL s_0x4313d0(void* t) { return vehicletype_loaded_0x4313d0(t); }
bool PUX_THISCALL s_0x4313e0(void* t) { return vehicletype_load_0x4313e0(t); }
void* PUX_THISCALL s_0x431780(void* t, u32 id, void* spawn) { return vehicletype_create_0x431780(t, id, spawn); }
void* PUX_THISCALL s_0x4297c0(void* t, Game* g, const char* name) { return packagetype_ctor_0x4297c0(t, g, name); }
void* PUX_THISCALL s_0x4298a0(void* t, u32 flags) { return packagetype_delete_0x4298a0(t, flags); }
void PUX_THISCALL s_0x4298c0(void* t) { packagetype_dtor_0x4298c0(t); }
bool PUX_THISCALL s_0x429980(void* t) { return packagetype_load_0x429980(t); }
void* PUX_THISCALL s_0x429a40(void* t, u32 id, void* spot, void* pickup, void* drop) { return packagetype_spawn_0x429a40(t, id, spot, pickup, drop); }

const Entry kTable_town[] = {
    {0x40dbc0, reinterpret_cast<void*>(&s_0x40dbc0), "AI graph constructor"},
    {0x40dc30, reinterpret_cast<void*>(&s_0x40dc30), "AI graph free"},
    {0x40dcb0, reinterpret_cast<void*>(&s_0x40dcb0), "AI graph add node"},
    {0x40dcd0, reinterpret_cast<void*>(&s_0x40dcd0), "AI graph node"},
    {0x40dcf0, reinterpret_cast<void*>(&s_0x40dcf0), "AI graph node position"},
    {0x40dd10, reinterpret_cast<void*>(&s_0x40dd10), "AI graph arrays"},
    {0x40dd60, reinterpret_cast<void*>(&s_0x40dd60), "AI graph link"},
    {0x40de10, reinterpret_cast<void*>(&s_0x40de10), "path finder relax"},
    {0x40ded0, reinterpret_cast<void*>(&s_0x40ded0), "path finder build"},
    {0x40e020, reinterpret_cast<void*>(&s_0x40e020), "path finder next hop"},
    {0x40e060, reinterpret_cast<void*>(&s_0x40e060), "path finder nearest node"},
    {0x42bd20, reinterpret_cast<void*>(&s_0x42bd20), "town constructor"},
    {0x42c270, reinterpret_cast<void*>(&s_0x42c270), "town delete"},
    {0x42c290, reinterpret_cast<void*>(&s_0x42c290), "town destructor"},
    {0x42c350, reinterpret_cast<void*>(&s_0x42c350), "town scene load"},
    {0x42c920, reinterpret_cast<void*>(&s_0x42c920), "town scene unload"},
    {0x42cfc0, reinterpret_cast<void*>(&s_0x42cfc0), "town update"},
    {0x423dc0, reinterpret_cast<void*>(&s_0x423dc0), "load the selected town"},
    {0x428850, reinterpret_cast<void*>(&s_0x428850), "rectangle set"},
    {0x428870, reinterpret_cast<void*>(&s_0x428870), "rectangle scale"},
    {0x42fff0, reinterpret_cast<void*>(&s_0x42fff0), "Marker delete"},
    {0x42f550, reinterpret_cast<void*>(&s_0x42f550), "Marker slot 1 (5.0)"},
    {0x4300b0, reinterpret_cast<void*>(&s_0x4300b0), "AnimRef delete"},
    {0x430100, reinterpret_cast<void*>(&s_0x430100), "SpawnPoint delete"},
    {0x430230, reinterpret_cast<void*>(&s_0x430230), "PickupPoint constructor"},
    {0x4302c0, reinterpret_cast<void*>(&s_0x4302c0), "PickupPoint delete"},
    {0x4303f0, reinterpret_cast<void*>(&s_0x4303f0), "DropPoint constructor"},
    {0x4304e0, reinterpret_cast<void*>(&s_0x4304e0), "DropPoint delete"},
    {0x430500, reinterpret_cast<void*>(&s_0x430500), "DropPoint destructor"},
    {0x430570, reinterpret_cast<void*>(&s_0x430570), "drop point: position"},
    {0x4305d0, reinterpret_cast<void*>(&s_0x4305d0), "drop point: show the arrow"},
    {0x4305e0, reinterpret_cast<void*>(&s_0x4305e0), "drop point: hide the arrow"},
    {0x4305f0, reinterpret_cast<void*>(&s_0x4305f0), "drop point: animate the arrow"},
    {0x430710, reinterpret_cast<void*>(&s_0x430710), "AiPoint delete"},
    {0x430760, reinterpret_cast<void*>(&s_0x430760), "FuelPoint delete"},
    {0x42e980, reinterpret_cast<void*>(&s_0x42e980), "Delivery Express markers"},
    {0x42f560, reinterpret_cast<void*>(&s_0x42f560), "Formula Express markers"},
    {0x42fb90, reinterpret_cast<void*>(&s_0x42fb90), "Thunder Race markers"},
    {0x423e60, reinterpret_cast<void*>(&s_0x423e60), "scan Towns"},
    {0x424030, reinterpret_cast<void*>(&s_0x424030), "scan Vehicles"},
    {0x4241b0, reinterpret_cast<void*>(&s_0x4241b0), "scan Packages"},
    {0x431110, reinterpret_cast<void*>(&s_0x431110), "VehicleType ctor"},
    {0x431300, reinterpret_cast<void*>(&s_0x431300), "VehicleType delete"},
    {0x431320, reinterpret_cast<void*>(&s_0x431320), "VehicleType dtor"},
    {0x4313d0, reinterpret_cast<void*>(&s_0x4313d0), "VehicleType loaded"},
    {0x4313e0, reinterpret_cast<void*>(&s_0x4313e0), "VehicleType load .vcfg"},
    {0x431780, reinterpret_cast<void*>(&s_0x431780), "VehicleType create car"},
    {0x4297c0, reinterpret_cast<void*>(&s_0x4297c0), "PackageType ctor"},
    {0x4298a0, reinterpret_cast<void*>(&s_0x4298a0), "PackageType delete"},
    {0x4298c0, reinterpret_cast<void*>(&s_0x4298c0), "PackageType dtor"},
    {0x429980, reinterpret_cast<void*>(&s_0x429980), "PackageType load"},
    {0x429a40, reinterpret_cast<void*>(&s_0x429a40), "PackageType spawn body"},
};
