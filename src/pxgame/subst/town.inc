// The town area's substitutes (src/game/town.h, content.h). Included by
// pxgame.cpp inside its anonymous namespace: closed here around the headers
// so that they are declared at namespace scope.
}  // namespace
#include "game/content.h"
namespace {
using namespace pux::game;

// ---- the AI graph and path finder ----
void* PUX_THISCALL s_0x40dec0(void* g, void* owner, int32_t n) { return aigraph_ctor_0x40dec0(g, owner, n); }
void PUX_THISCALL s_0x40df30(void* g) { aigraph_free_0x40df30(g); }
void PUX_THISCALL s_0x40dfb0(void* g, CcNull* n) { aigraph_add_0x40dfb0(g, n); }
CcNull* PUX_THISCALL s_0x40dfd0(void* g, int32_t i) { return aigraph_node_0x40dfd0(g, i); }
CcCoord3d* PUX_THISCALL s_0x40dff0(void* g, int32_t i) { return aigraph_pos_0x40dff0(g, i); }
void PUX_THISCALL s_0x40e010(void* g) { aigraph_alloc_0x40e010(g); }
void PUX_THISCALL s_0x40e060(void* g, int32_t i, int32_t j) { aigraph_link_0x40e060<long double>(g, i, j); }
void PUX_THISCALL s_0x40e110(void* g, int32_t s) { pathfinder_relax_0x40e110<long double>(g, s); }
bool PUX_THISCALL s_0x40e1d0(void* g) { return pathfinder_build_0x40e1d0<long double>(g); }
int32_t PUX_THISCALL s_0x40e320(void* g, int32_t i, int32_t j) { return pathfinder_next_0x40e320(g, i, j); }
int32_t PUX_THISCALL s_0x40e360(void* g, const CcCoord3d* p) { return pathfinder_nearest_0x40e360<long double>(g, p); }

// ---- the town ----
void* PUX_THISCALL s_0x42ceb0(void* t, Game* g, const char* n, const char* v) { return town_ctor_0x42ceb0(t, g, n, v); }
void* PUX_THISCALL s_0x42d420(void* t, u32 f) { return town_delete_0x42d420(t, f); }
void PUX_THISCALL s_0x42d440(void* t) { town_dtor_0x42d440(t); }
bool PUX_THISCALL s_0x42d500(void* t) { return town_load_0x42d500<long double>(t); }
void PUX_THISCALL s_0x42dbe0(void* t) { obj_0x42dbe0(t); }
void PUX_THISCALL s_0x42e270(void* t) { town_update_0x42e270<long double>(t); }
bool PUX_THISCALL s_0x424a00(Game* g) { return game_load_town_0x424a00<long double>(g); }
void PUX_THISCALL s_0x429860(void* r, float a, float b, float c, float d) { rect_set_0x429860(r, a, b, c, d); }
void PUX_THISCALL s_0x429880(void* r, float x, float y) { rect_scale_0x429880<long double>(r, x, y); }

// ---- markers and their loaders ----
void* PUX_THISCALL s_0x431520(void* m, u32 f) { return marker_delete_0x431520(m, f); }
float PUX_THISCALL s_0x430970(void* m) { return marker_slot1_0x430970(m); }
void* PUX_THISCALL s_0x4315e0(void* a, u32 f) { return animref_delete_0x4315e0(a, f); }
void* PUX_THISCALL s_0x431630(void* m, u32 f) { return spawnpoint_delete_0x431630(m, f); }
// 0x431680 is substituted by the entity area (spawn_distance); this port stays for town.h callers.
void* PUX_THISCALL s_0x431760(void* m, void* t, CcNull* n, const char* a, const char* d) { return pickuppoint_ctor_0x431760(m, t, n, a, d); }
void* PUX_THISCALL s_0x4317f0(void* m, u32 f) { return pickuppoint_delete_0x4317f0(m, f); }
void* PUX_THISCALL s_0x431920(void* m, void* t, CcNull* n, const char* a, const char* d) { return droppoint_ctor_0x431920(m, t, n, a, d); }
void* PUX_THISCALL s_0x431a10(void* m, u32 f) { return droppoint_delete_0x431a10(m, f); }
void PUX_THISCALL s_0x431a30(void* m) { droppoint_dtor_0x431a30(m); }
float* PUX_THISCALL s_0x431aa0(void* m, float* out) { return droppoint_pos_0x431aa0(m, out); }
void PUX_THISCALL s_0x431b00(void* m) { droppoint_show_0x431b00(m); }
void PUX_THISCALL s_0x431b10(void* m) { droppoint_hide_0x431b10(m); }
void PUX_THISCALL s_0x431b20(void* m, float dt) { droppoint_animate_0x431b20<long double>(m, dt); }
void* PUX_THISCALL s_0x431c40(void* m, u32 f) { return aipoint_delete_0x431c40(m, f); }
void* PUX_THISCALL s_0x431c90(void* m, u32 f) { return fuelpoint_delete_0x431c90(m, f); }
bool PUX_THISCALL s_0x42fc30(void* t) { return town_markers_delivery_0x42fc30<long double>(t); }
bool PUX_THISCALL s_0x430980(void* t) { return town_markers_formula_0x430980<long double>(t); }
bool PUX_THISCALL s_0x430fb0(void* t) { return town_markers_thunder_0x430fb0<long double>(t); }

// ---- content lists ----
// ---- content lists (content.h): substitutes ----
void PUX_THISCALL s_0x424aa0(Game* g) { towns_scan_0x424aa0(g); }
void PUX_THISCALL s_0x424c70(Game* g) { vehicles_scan_0x424c70(g); }
void PUX_THISCALL s_0x424df0(Game* g) { sponsors_scan_0x424df0(g); }
void* PUX_THISCALL s_0x42c6a0(void* o, Game* g, const char* name) { return sponsor_ctor_0x42c6a0(o, g, name); }
void PUX_THISCALL s_0x42c730(void* o) { sponsor_dtor_0x42c730(o); }
u8 PUX_THISCALL s_0x42c7c0(void* o) { return sponsor_load_0x42c7c0(o) ? 1 : 0; }
void PUX_THISCALL s_0x424f20(Game* g) { packages_scan_0x424f20(g); }
void* PUX_THISCALL s_0x432660(void* t, Game* g, const char* folder, const char* stem) { return vehicletype_ctor_0x432660(t, g, folder, stem); }
void* PUX_THISCALL s_0x432850(void* t, u32 flags) { return vehicletype_delete_0x432850(t, flags); }
void PUX_THISCALL s_0x432870(void* t) { vehicletype_dtor_0x432870(t); }
bool PUX_THISCALL s_0x432920(void* t) { return vehicletype_loaded_0x432920(t); }
bool PUX_THISCALL s_0x432930(void* t) { return vehicletype_load_0x432930(t); }
void* PUX_THISCALL s_0x432cd0(void* t, u32 id, void* spawn) { return vehicletype_create_0x432cd0(t, id, spawn); }
void* PUX_THISCALL s_0x42a750(void* t, Game* g, const char* name) { return packagetype_ctor_0x42a750(t, g, name); }
void* PUX_THISCALL s_0x42a830(void* t, u32 flags) { return packagetype_delete_0x42a830(t, flags); }
void PUX_THISCALL s_0x42a850(void* t) { packagetype_dtor_0x42a850(t); }
bool PUX_THISCALL s_0x42a910(void* t) { return packagetype_load_0x42a910(t); }
void* PUX_THISCALL s_0x42a9d0(void* t, u32 id, void* spot, void* pickup, void* drop) { return packagetype_spawn_0x42a9d0(t, id, spot, pickup, drop); }

const Entry kTable_town[] = {
    {0x40dec0, reinterpret_cast<void*>(&s_0x40dec0), "AI graph constructor"},
    {0x40df30, reinterpret_cast<void*>(&s_0x40df30), "AI graph free"},
    {0x40dfb0, reinterpret_cast<void*>(&s_0x40dfb0), "AI graph add node"},
    {0x40dfd0, reinterpret_cast<void*>(&s_0x40dfd0), "AI graph node"},
    {0x40dff0, reinterpret_cast<void*>(&s_0x40dff0), "AI graph node position"},
    {0x40e010, reinterpret_cast<void*>(&s_0x40e010), "AI graph arrays"},
    {0x40e060, reinterpret_cast<void*>(&s_0x40e060), "AI graph link"},
    {0x40e110, reinterpret_cast<void*>(&s_0x40e110), "path finder relax"},
    {0x40e1d0, reinterpret_cast<void*>(&s_0x40e1d0), "path finder build"},
    {0x40e320, reinterpret_cast<void*>(&s_0x40e320), "path finder next hop"},
    {0x40e360, reinterpret_cast<void*>(&s_0x40e360), "path finder nearest node"},
    {0x42ceb0, reinterpret_cast<void*>(&s_0x42ceb0), "town constructor"},
    {0x42d420, reinterpret_cast<void*>(&s_0x42d420), "town delete"},
    {0x42d440, reinterpret_cast<void*>(&s_0x42d440), "town destructor"},
    {0x42d500, reinterpret_cast<void*>(&s_0x42d500), "town scene load"},
    {0x42dbe0, reinterpret_cast<void*>(&s_0x42dbe0), "town scene unload"},
    {0x42e270, reinterpret_cast<void*>(&s_0x42e270), "town update"},
    {0x424a00, reinterpret_cast<void*>(&s_0x424a00), "load the selected town"},
    {0x429860, reinterpret_cast<void*>(&s_0x429860), "rectangle set"},
    {0x429880, reinterpret_cast<void*>(&s_0x429880), "rectangle scale"},
    {0x431520, reinterpret_cast<void*>(&s_0x431520), "Marker delete"},
    {0x430970, reinterpret_cast<void*>(&s_0x430970), "Marker slot 1 (5.0)"},
    {0x4315e0, reinterpret_cast<void*>(&s_0x4315e0), "AnimRef delete"},
    {0x431630, reinterpret_cast<void*>(&s_0x431630), "SpawnPoint delete"},
    {0x431760, reinterpret_cast<void*>(&s_0x431760), "PickupPoint constructor"},
    {0x4317f0, reinterpret_cast<void*>(&s_0x4317f0), "PickupPoint delete"},
    {0x431920, reinterpret_cast<void*>(&s_0x431920), "DropPoint constructor"},
    {0x431a10, reinterpret_cast<void*>(&s_0x431a10), "DropPoint delete"},
    {0x431a30, reinterpret_cast<void*>(&s_0x431a30), "DropPoint destructor"},
    {0x431aa0, reinterpret_cast<void*>(&s_0x431aa0), "drop point: position"},
    {0x431b00, reinterpret_cast<void*>(&s_0x431b00), "drop point: show the arrow"},
    {0x431b10, reinterpret_cast<void*>(&s_0x431b10), "drop point: hide the arrow"},
    {0x431b20, reinterpret_cast<void*>(&s_0x431b20), "drop point: animate the arrow"},
    {0x431c40, reinterpret_cast<void*>(&s_0x431c40), "AiPoint delete"},
    {0x431c90, reinterpret_cast<void*>(&s_0x431c90), "FuelPoint delete"},
    {0x42fc30, reinterpret_cast<void*>(&s_0x42fc30), "Delivery Express markers"},
    {0x430980, reinterpret_cast<void*>(&s_0x430980), "Formula Express markers"},
    {0x430fb0, reinterpret_cast<void*>(&s_0x430fb0), "Thunder Race markers"},
    {0x424aa0, reinterpret_cast<void*>(&s_0x424aa0), "scan Towns"},
    {0x424c70, reinterpret_cast<void*>(&s_0x424c70), "scan Vehicles"},
    {0x424df0, reinterpret_cast<void*>(&s_0x424df0), "scan Sponsors"},
    {0x42c6a0, reinterpret_cast<void*>(&s_0x42c6a0), "Sponsor ctor"},
    {0x42c730, reinterpret_cast<void*>(&s_0x42c730), "Sponsor dtor body"},
    {0x42c7c0, reinterpret_cast<void*>(&s_0x42c7c0), "Sponsor load"},
    {0x424f20, reinterpret_cast<void*>(&s_0x424f20), "scan Packages"},
    {0x432660, reinterpret_cast<void*>(&s_0x432660), "VehicleType ctor"},
    {0x432850, reinterpret_cast<void*>(&s_0x432850), "VehicleType delete"},
    {0x432870, reinterpret_cast<void*>(&s_0x432870), "VehicleType dtor"},
    {0x432920, reinterpret_cast<void*>(&s_0x432920), "VehicleType loaded"},
    {0x432930, reinterpret_cast<void*>(&s_0x432930), "VehicleType load .vcfg"},
    {0x432cd0, reinterpret_cast<void*>(&s_0x432cd0), "VehicleType create car"},
    {0x42a750, reinterpret_cast<void*>(&s_0x42a750), "PackageType ctor"},
    {0x42a830, reinterpret_cast<void*>(&s_0x42a830), "PackageType delete"},
    {0x42a850, reinterpret_cast<void*>(&s_0x42a850), "PackageType dtor"},
    {0x42a910, reinterpret_cast<void*>(&s_0x42a910), "PackageType load"},
    {0x42a9d0, reinterpret_cast<void*>(&s_0x42a9d0), "PackageType spawn body"},
};
