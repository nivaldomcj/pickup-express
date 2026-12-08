// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/leaf.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 75 of PT-BR's 85.
// Substitutes for the leaf helpers, the language file and the game messages
// (src/game/leaf.h, lang.h, messages.h). Included inside pxgame.cpp's
// anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
namespace {

// ---- game object 0x41bd50-0x41c440 ----
void PUX_THISCALL s_0x41bd50(Game* g, u32 s) { game_request_state_0x41bd50(g, s); }
void PUX_THISCALL s_0x41bd60(Game* g, u32 s) { game_request_sub_0x41bd60(g, s); }
void PUX_THISCALL s_0x41bd80(Game* g, u32 s) { game_request_sub2_0x41bd80(g, s); }
u8* PUX_THISCALL s_0x41bda0(Game* g) { return game_rank_0x41bda0(g); }
u8* PUX_THISCALL s_0x41be30(Game* g) { return game_rank_0x41be30(g); }
u8* PUX_THISCALL s_0x41bec0(Game* g) { return game_race_order_0x41bec0<long double>(g); }
u8* PUX_THISCALL s_0x41c080(Game* g) { return game_rank_0x41c080(g); }
u8* PUX_THISCALL s_0x41c110(Game* g, u8* p) { return game_next_player_0x41c110(g, p); }
u8* PUX_THISCALL s_0x41c130(Game* g, u8* p) { return game_next_human_0x41c130(g, p); }
u8* PUX_THISCALL s_0x41c160(Game* g, u8* p) { return game_next_driver_0x41c160(g, p); }
u8* PUX_THISCALL s_0x41c180(Game* g, u8* p) { return game_next_character_0x41c180(g, p); }
u8* PUX_THISCALL s_0x41c1a0(Game* g, u8* p) { return game_next_vehicle_type_0x41c1a0(g, p); }
u8* PUX_THISCALL s_0x41c1c0(Game* g, u8* p) { return game_next_town_0x41c1c0(g, p); }
u32 PUX_THISCALL s_0x41c1e0(Game* g) { return game_count_players_0x41c1e0(g); }
u8* PUX_THISCALL s_0x41c200(Game* g, u32 id) { return game_object_by_id_0x41c200(g, id); }
u32 PUX_THISCALL s_0x41c230(Game* g) { return game_count_characters_0x41c230(g); }
u8* PUX_THISCALL s_0x41c250(Game* g, int32_t i) { return game_character_0x41c250(g, i); }
u8* PUX_THISCALL s_0x41c280(Game* g, const char* n) { return game_find_character_0x41c280(g, n); }
u32 PUX_THISCALL s_0x41c2c0(Game* g) { return game_count_vehicle_types_0x41c2c0(g); }
u8* PUX_THISCALL s_0x41c2e0(Game* g, int32_t i) { return game_vehicle_type_0x41c2e0(g, i); }
u8* PUX_THISCALL s_0x41c310(Game* g, const char* n) { return game_find_vehicle_type_0x41c310(g, n); }
u32 PUX_THISCALL s_0x41c350(Game* g) { return game_count_package_types_0x41c350(g); }
u8* PUX_THISCALL s_0x41c380(Game* g, u32 i) { return game_package_type_0x41c380(g, i); }
u8* PUX_THISCALL s_0x41c3b0(Game* g, const char* n) { return game_find_package_type_0x41c3b0(g, n); }
u32 PUX_THISCALL s_0x41c3f0(Game* g) { return game_count_free_package_types_0x41c3f0(g); }
u8* PUX_THISCALL s_0x41c440(Game* g, u32 i) { return game_free_package_type_0x41c440(g, i); }

// ---- town 0x42ce80-0x42d200 ----
u32 PUX_THISCALL s_0x42ce80(void* t) { return town_count_cars_0x42ce80(t); }
u8* PUX_THISCALL s_0x42cea0(void* t, u32 id) { return town_car_by_id_0x42cea0(t, id); }
u8* PUX_THISCALL s_0x42ced0(void* t) { return town_find_car_0x42ced0(t); }
u32 PUX_THISCALL s_0x42cf00(void* t) { return town_count_packages_0x42cf00(t); }
u32 PUX_THISCALL s_0x42cf40(void* t) { return town_count_0x42cf40(t); }
u32 PUX_THISCALL s_0x42cf70(void* t) { return town_count_spawns_0x42cf70(t); }
u8* PUX_THISCALL s_0x42cfa0(void* t, int32_t i) { return town_spawn_0x42cfa0(t, i); }
u32 PUX_THISCALL s_0x42cfd0(void* t) { return town_count_pickups_0x42cfd0(t); }
u8* PUX_THISCALL s_0x42d000(void* t, int32_t i) { return town_pickup_0x42d000(t, i); }
u8* PUX_THISCALL s_0x42d030(void* t, const char* n) { return town_find_pickup_0x42d030(t, n); }
u8* PUX_THISCALL s_0x42d090(void* t, const char* n) { return town_find_drop_0x42d090(t, n); }
u32 PUX_THISCALL s_0x42d0f0(void* t) { return town_count_ai_points_0x42d0f0(t); }
u8* PUX_THISCALL s_0x42d120(void* t, u8* p) { return town_next_body_0x42d120(t, p); }
u8* PUX_THISCALL s_0x42d140(void* t, u8* p) { return town_next_car_0x42d140(t, p); }
u8* PUX_THISCALL s_0x42d160(void* t, u8* p) { return town_next_spawn_0x42d160(t, p); }
u8* PUX_THISCALL s_0x42d180(void* t, u8* p) { return town_next_pickup_0x42d180(t, p); }
u8* PUX_THISCALL s_0x42d1a0(void* t, u8* p) { return town_next_0x42d1a0(t, p); }
u8* PUX_THISCALL s_0x42d1c0(void* t, u8* p) { return town_next_drop_0x42d1c0(t, p); }
u8* PUX_THISCALL s_0x42d1e0(void* t, u8* p) { return town_next_fuel_0x42d1e0(t, p); }
u8* PUX_THISCALL s_0x42d200(void* t, u8* p) { return town_next_package_0x42d200(t, p); }

// ---- markers ----
CcRoom* PUX_THISCALL s_0x430110(void* m) { return marker_room_0x430110(m); }
char* PUX_THISCALL s_0x430120(void* m) { return marker_name_0x430120(m); }
bool PUX_THISCALL s_0x430140(void* m, void* out) { return marker_place_0x430140(m, out); }
CcCoord3d* PUX_THISCALL s_0x4301a0(void* m) { return marker_pos_0x4301a0(m); }
bool PUX_THISCALL s_0x430430(void* m, void* t) { return pickup_allows_0x430430(m, t); }
bool PUX_THISCALL s_0x4304a0(void* m, void* t) { return pickup_denies_0x4304a0(m, t); }
bool PUX_THISCALL s_0x430770(void* m, void* t) { return drop_allows_0x430770(m, t); }
bool PUX_THISCALL s_0x4307e0(void* m, void* t) { return drop_denies_0x4307e0(m, t); }

// ---- players ----
bool PUX_THISCALL s_0x42b430(void* p) { return player_is_local_0x42b430(p); }
bool PUX_THISCALL s_0x42b450(void* p) { return player_is_here_0x42b450(p); }
u32 PUX_THISCALL s_0x42b490(void* p) { return player_finished_0x42b490(p); }  // xor eax; setg al
void PUX_THISCALL s_0x42b4a0(void* p, u32 v) { player_set_48_0x42b4a0(p, v); }
char* PUX_THISCALL s_0x42b4f0(void* p) { return player_name_0x42b4f0(p); }
char* PUX_THISCALL s_0x42b500(void* p) { return player_character_name_0x42b500(p); }
char* PUX_THISCALL s_0x42b520(void* p) { return player_vehicle_name_0x42b520(p); }

// ---- settings ----
// cdecl (settings, format, ...): eax 0 or 1 (xor eax; setne al).
u32 PUX_CDECL s_0x40ef50(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const bool r = config_is_locked_0x40ef50(c, fmt, ap);
    __builtin_va_end(ap);
    return r;
}

// ---- language file ----
void* PUX_THISCALL s_0x411ac0(void* t, const char* n) { return lang_init_0x411ac0(t, n); }
void PUX_THISCALL s_0x411b00(void* t) { lang_free_0x411b00(t); }
bool PUX_THISCALL s_0x411b70(void* t, const char* path) { return lang_load_0x411b70(t, path); }
char* PUX_THISCALL s_0x411de0(void* t, u32 id) { return lang_get_0x411de0(t, id); }
void* PUX_THISCALL s_0x411e10(void* e, void* t, u32 id, const char* s) { return lang_entry_0x411e10(e, t, id, s); }

// ---- game messages ----
void* PUX_THISCALL s_0x40fb80(void* m, u32 a, u32 type) {  // returns the message (mov eax, ecx)
    msg_init(m, a, type);
    return m;
}
void PUX_THISCALL s_0x40fba0(void* m, Game* g) { msg_deliver_0x40fba0(m, g); }
void PUX_THISCALL s_0x40fbe0(void* m, u32 to, u32 flag) { msg_send(m, to, flag); }
void PUX_THISCALL s_0x40fc90(void* m, Game* g, u32 flag) { msg_broadcast_0x40fc90(m, g, flag); }
void PUX_THISCALL s_0x40fd40(void* m, Game* g, void* p, u32 flag) { msg_send_to_0x40fd40(m, g, p, flag); }
void PUX_THISCALL s_0x40fdd0(void* m, Game* g, u32 flag) { msg_send_host_0x40fdd0(m, g, flag); }
void PUX_THISCALL s_0x40fe60(void* m, void* p) { msg_player_info_0x40fe60(m, p); }
void PUX_THISCALL s_0x40ff20(void* m, void* b) { msg_body_state_0x40ff20<long double>(m, b); }

#define LEAF(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_leaf[] = {
    LEAF(0x41bd50, "game: request state"),
    LEAF(0x41bd60, "game: request sub-state +0x288"),
    LEAF(0x41bd80, "game: request sub-state +0x28c"),
    LEAF(0x41bda0, "game: players by +0x4c"),
    LEAF(0x41be30, "game: players by +0x48"),
    LEAF(0x41bec0, "game: race order"),
    LEAF(0x41c080, "game: players by +0x54"),
    LEAF(0x41c110, "game: next player"),
    LEAF(0x41c130, "game: next human player"),
    LEAF(0x41c160, "game: next driver"),
    LEAF(0x41c180, "game: next character"),
    LEAF(0x41c1a0, "game: next vehicle type"),
    LEAF(0x41c1c0, "game: next town"),
    LEAF(0x41c1e0, "game: count players"),
    LEAF(0x41c200, "game: object by id"),
    LEAF(0x41c230, "game: count characters"),
    LEAF(0x41c250, "game: character by index"),
    LEAF(0x41c280, "game: character by name"),
    LEAF(0x41c2c0, "game: count vehicle types"),
    LEAF(0x41c2e0, "game: vehicle type by index"),
    LEAF(0x41c310, "game: vehicle type by name"),
    LEAF(0x41c350, "game: count package types"),
    LEAF(0x41c380, "game: package type by index"),
    LEAF(0x41c3b0, "game: package type by name"),
    LEAF(0x41c3f0, "game: count free package types"),
    LEAF(0x41c440, "game: free package type by index"),
    LEAF(0x42ce80, "town: count cars"),
    LEAF(0x42cea0, "town: car by id"),
    LEAF(0x42ced0, "town: find car"),
    LEAF(0x42cf00, "town: count package bodies"),
    LEAF(0x42cf40, "town: count list +0x194"),
    LEAF(0x42cf70, "town: count spawn points"),
    LEAF(0x42cfa0, "town: spawn point by index"),
    LEAF(0x42cfd0, "town: count pickup points"),
    LEAF(0x42d000, "town: pickup point by index"),
    LEAF(0x42d030, "town: pickup point by name"),
    LEAF(0x42d090, "town: drop point by name"),
    LEAF(0x42d0f0, "town: count AI points"),
    LEAF(0x42d120, "town: next body"),
    LEAF(0x42d140, "town: next car"),
    LEAF(0x42d160, "town: next spawn point"),
    LEAF(0x42d180, "town: next pickup point"),
    LEAF(0x42d1a0, "town: next of list +0x194"),
    LEAF(0x42d1c0, "town: next drop point"),
    LEAF(0x42d1e0, "town: next fuel point"),
    LEAF(0x42d200, "town: next package body"),
    LEAF(0x430110, "marker: room"),
    LEAF(0x430120, "marker: name"),
    LEAF(0x430140, "marker: placement"),
    LEAF(0x4301a0, "marker: position"),
    LEAF(0x430430, "pickup point: allowed"),
    LEAF(0x4304a0, "pickup point: denied"),
    LEAF(0x430770, "drop point: allowed"),
    LEAF(0x4307e0, "drop point: denied (inverted)"),
    LEAF(0x42b430, "player: is local"),
    LEAF(0x42b450, "player: is run here"),
    LEAF(0x42b490, "player: +0x48 > 0"),
    LEAF(0x42b4a0, "player: set +0x48 and broadcast"),
    LEAF(0x42b4f0, "player: name"),
    LEAF(0x42b500, "player: character name"),
    LEAF(0x42b520, "player: vehicle type name"),
    LEAF(0x40ef50, "settings: is locked"),
    LEAF(0x411ac0, "language: table constructor"),
    LEAF(0x411b00, "language: free"),
    LEAF(0x411b70, "language: load .lang"),
    LEAF(0x411de0, "language: string by id"),
    LEAF(0x411e10, "language: entry constructor"),
    LEAF(0x40fb80, "message: constructor"),
    LEAF(0x40fba0, "message: deliver"),
    LEAF(0x40fbe0, "message: send"),
    LEAF(0x40fc90, "message: broadcast (host)"),
    LEAF(0x40fd40, "message: send to a player (host)"),
    LEAF(0x40fdd0, "message: send to the host"),
    LEAF(0x40fe60, "message: player info"),
    LEAF(0x40ff20, "message: car state"),
};
#undef LEAF
