// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/leaf.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 85 of PT-BR's 85.
// Substitutes for the leaf helpers, the language file and the game messages
// (src/game/leaf.h, lang.h, messages.h). Included inside pxgame.cpp's
// anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
namespace {

// ---- game object 0x41ba30-0x41c130 ----
void PUX_THISCALL s_0x41ba30(Game* g, u32 s) { game_request_state_0x41ba30(g, s); }
void PUX_THISCALL s_0x41ba40(Game* g, u32 s) { game_request_sub_0x41ba40(g, s); }
void PUX_THISCALL s_0x41ba60(Game* g, u32 s) { game_request_sub2_0x41ba60(g, s); }
u8* PUX_THISCALL s_0x41ba80(Game* g) { return game_rank_0x41ba80(g); }
u8* PUX_THISCALL s_0x41bb10(Game* g) { return game_rank_0x41bb10(g); }
u8* PUX_THISCALL s_0x41bba0(Game* g) { return game_race_order_0x41bba0<long double>(g); }
u8* PUX_THISCALL s_0x41bd70(Game* g) { return game_rank_0x41bd70(g); }
u8* PUX_THISCALL s_0x41be00(Game* g, u8* p) { return game_next_player_0x41be00(g, p); }
u8* PUX_THISCALL s_0x41be20(Game* g, u8* p) { return game_next_human_0x41be20(g, p); }
u8* PUX_THISCALL s_0x41be50(Game* g, u8* p) { return game_next_driver_0x41be50(g, p); }
u8* PUX_THISCALL s_0x41be70(Game* g, u8* p) { return game_next_character_0x41be70(g, p); }
u8* PUX_THISCALL s_0x41be90(Game* g, u8* p) { return game_next_vehicle_type_0x41be90(g, p); }
u8* PUX_THISCALL s_0x41beb0(Game* g, u8* p) { return game_next_town_0x41beb0(g, p); }
u32 PUX_THISCALL s_0x41bed0(Game* g) { return game_count_players_0x41bed0(g); }
u8* PUX_THISCALL s_0x41bef0(Game* g, u32 id) { return game_object_by_id_0x41bef0(g, id); }
u32 PUX_THISCALL s_0x41bf20(Game* g) { return game_count_characters_0x41bf20(g); }
u8* PUX_THISCALL s_0x41bf40(Game* g, int32_t i) { return game_character_0x41bf40(g, i); }
u8* PUX_THISCALL s_0x41bf70(Game* g, const char* n) { return game_find_character_0x41bf70(g, n); }
u32 PUX_THISCALL s_0x41bfb0(Game* g) { return game_count_vehicle_types_0x41bfb0(g); }
u8* PUX_THISCALL s_0x41bfd0(Game* g, int32_t i) { return game_vehicle_type_0x41bfd0(g, i); }
u8* PUX_THISCALL s_0x41c000(Game* g, const char* n) { return game_find_vehicle_type_0x41c000(g, n); }
u32 PUX_THISCALL s_0x41c040(Game* g) { return game_count_package_types_0x41c040(g); }
u8* PUX_THISCALL s_0x41c070(Game* g, u32 i) { return game_package_type_0x41c070(g, i); }
u8* PUX_THISCALL s_0x41c0a0(Game* g, const char* n) { return game_find_package_type_0x41c0a0(g, n); }
u32 PUX_THISCALL s_0x41c0e0(Game* g) { return game_count_free_package_types_0x41c0e0(g); }
u8* PUX_THISCALL s_0x41c130(Game* g, u32 i) { return game_free_package_type_0x41c130(g, i); }

// ---- town 0x42cc10-0x42cf90 ----
u32 PUX_THISCALL s_0x42cc10(void* t) { return town_count_cars_0x42cc10(t); }
u8* PUX_THISCALL s_0x42cc30(void* t, u32 id) { return town_car_by_id_0x42cc30(t, id); }
u8* PUX_THISCALL s_0x42cc60(void* t) { return town_find_car_0x42cc60(t); }
u32 PUX_THISCALL s_0x42cc90(void* t) { return town_count_packages_0x42cc90(t); }
u32 PUX_THISCALL s_0x42ccd0(void* t) { return town_count_0x42ccd0(t); }
u32 PUX_THISCALL s_0x42cd00(void* t) { return town_count_spawns_0x42cd00(t); }
u8* PUX_THISCALL s_0x42cd30(void* t, int32_t i) { return town_spawn_0x42cd30(t, i); }
u32 PUX_THISCALL s_0x42cd60(void* t) { return town_count_pickups_0x42cd60(t); }
u8* PUX_THISCALL s_0x42cd90(void* t, int32_t i) { return town_pickup_0x42cd90(t, i); }
u8* PUX_THISCALL s_0x42cdc0(void* t, const char* n) { return town_find_pickup_0x42cdc0(t, n); }
u8* PUX_THISCALL s_0x42ce20(void* t, const char* n) { return town_find_drop_0x42ce20(t, n); }
u32 PUX_THISCALL s_0x42ce80(void* t) { return town_count_ai_points_0x42ce80(t); }
u8* PUX_THISCALL s_0x42ceb0(void* t, u8* p) { return town_next_body_0x42ceb0(t, p); }
u8* PUX_THISCALL s_0x42ced0(void* t, u8* p) { return town_next_car_0x42ced0(t, p); }
u8* PUX_THISCALL s_0x42cef0(void* t, u8* p) { return town_next_spawn_0x42cef0(t, p); }
u8* PUX_THISCALL s_0x42cf10(void* t, u8* p) { return town_next_pickup_0x42cf10(t, p); }
u8* PUX_THISCALL s_0x42cf30(void* t, u8* p) { return town_next_0x42cf30(t, p); }
u8* PUX_THISCALL s_0x42cf50(void* t, u8* p) { return town_next_drop_0x42cf50(t, p); }
u8* PUX_THISCALL s_0x42cf70(void* t, u8* p) { return town_next_fuel_0x42cf70(t, p); }
u8* PUX_THISCALL s_0x42cf90(void* t, u8* p) { return town_next_package_0x42cf90(t, p); }

// ---- markers ----
CcRoom* PUX_THISCALL s_0x430010(void* m) { return marker_room_0x430010(m); }
char* PUX_THISCALL s_0x430020(void* m) { return marker_name_0x430020(m); }
bool PUX_THISCALL s_0x430040(void* m, void* out) { return marker_place_0x430040(m, out); }
CcCoord3d* PUX_THISCALL s_0x4300a0(void* m) { return marker_pos_0x4300a0(m); }
bool PUX_THISCALL s_0x430330(void* m, void* t) { return pickup_allows_0x430330(m, t); }
bool PUX_THISCALL s_0x430390(void* m, void* t) { return pickup_denies_0x430390(m, t); }
bool PUX_THISCALL s_0x430650(void* m, void* t) { return drop_allows_0x430650(m, t); }
bool PUX_THISCALL s_0x4306b0(void* m, void* t) { return drop_denies_0x4306b0(m, t); }

// ---- players ----
bool PUX_THISCALL s_0x42b1e0(void* p) { return player_is_local_0x42b1e0(p); }
bool PUX_THISCALL s_0x42b200(void* p) { return player_is_here_0x42b200(p); }
u32 PUX_THISCALL s_0x42b240(void* p) { return player_finished_0x42b240(p); }  // xor eax; setg al
void PUX_THISCALL s_0x42b250(void* p, u32 v) { player_set_48_0x42b250(p, v); }
char* PUX_THISCALL s_0x42b2a0(void* p) { return player_name_0x42b2a0(p); }
char* PUX_THISCALL s_0x42b2b0(void* p) { return player_character_name_0x42b2b0(p); }
char* PUX_THISCALL s_0x42b2d0(void* p) { return player_vehicle_name_0x42b2d0(p); }

// ---- settings ----
// cdecl (settings, format, ...): eax 0 or 1 (xor eax; setne al).
u32 PUX_CDECL s_0x40ec10(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const bool r = config_is_locked_0x40ec10(c, fmt, ap);
    __builtin_va_end(ap);
    return r;
}
u32 PUX_THISCALL s_0x40eda0(void* c) { return config_get_24_0x40eda0(c); }
void PUX_THISCALL s_0x40edb0(void* c, u32 v) { config_set_24_0x40edb0(c, v); }
float PUX_THISCALL s_0x40ede0(void* c) { return config_get_28_0x40ede0(c); }
void PUX_THISCALL s_0x40edf0(void* c, u32 v) { at<u32>(c, 0x28) = v; }  // the argument's dword, as config_set_28
float PUX_THISCALL s_0x40ee00(void* c) { return config_get_2c_0x40ee00(c); }
void PUX_THISCALL s_0x40ee10(void* c, u32 v) { at<u32>(c, 0x2c) = v; }
u8 PUX_THISCALL s_0x40edc0(void* c) { return config_get_30_0x40edc0(c); }
void PUX_THISCALL s_0x40edd0(void* c, u8 v) { config_set_30_0x40edd0(c, v); }
u8 PUX_THISCALL s_0x40ee20(void* c) { return config_get_31_0x40ee20(c); }
void PUX_THISCALL s_0x40ee30(void* c, u8 v) { config_set_31_0x40ee30(c, v); }

// ---- language file ----
void* PUX_THISCALL s_0x411540(void* t, const char* n) { return lang_init_0x411540(t, n); }
void PUX_THISCALL s_0x411580(void* t) { lang_free_0x411580(t); }
bool PUX_THISCALL s_0x4115e0(void* t, const char* path) { return lang_load_0x4115e0(t, path); }
char* PUX_THISCALL s_0x411850(void* t, u32 id) { return lang_get_0x411850(t, id); }
void* PUX_THISCALL s_0x411880(void* e, void* t, u32 id, const char* s) { return lang_entry_0x411880(e, t, id, s); }

// ---- game messages ----
void* PUX_THISCALL s_0x40f680(void* m, u32 a, u32 type) {  // returns the message (mov eax, ecx)
    msg_init(m, a, type);
    return m;
}
void PUX_THISCALL s_0x40f6a0(void* m, Game* g) { msg_deliver_0x40f6a0(m, g); }
void PUX_THISCALL s_0x40f6d0(void* m, u32 to, u32 flag) { msg_send(m, to, flag); }
void PUX_THISCALL s_0x40f780(void* m, Game* g, u32 flag) { msg_broadcast_0x40f780(m, g, flag); }
void PUX_THISCALL s_0x40f830(void* m, Game* g, void* p, u32 flag) { msg_send_to_0x40f830(m, g, p, flag); }
void PUX_THISCALL s_0x40f8c0(void* m, Game* g, u32 flag) { msg_send_host_0x40f8c0(m, g, flag); }
void PUX_THISCALL s_0x40f950(void* m, void* p) { msg_player_info_0x40f950(m, p); }
void PUX_THISCALL s_0x40f9d0(void* m, void* b) { msg_body_state_0x40f9d0<long double>(m, b); }

#define LEAF(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_leaf[] = {
    LEAF(0x41ba30, "game: request state"),
    LEAF(0x41ba40, "game: request sub-state +0x288"),
    LEAF(0x41ba60, "game: request sub-state +0x28c"),
    LEAF(0x41ba80, "game: players by +0x4c"),
    LEAF(0x41bb10, "game: players by +0x48"),
    LEAF(0x41bba0, "game: race order"),
    LEAF(0x41bd70, "game: players by +0x54"),
    LEAF(0x41be00, "game: next player"),
    LEAF(0x41be20, "game: next human player"),
    LEAF(0x41be50, "game: next driver"),
    LEAF(0x41be70, "game: next character"),
    LEAF(0x41be90, "game: next vehicle type"),
    LEAF(0x41beb0, "game: next town"),
    LEAF(0x41bed0, "game: count players"),
    LEAF(0x41bef0, "game: object by id"),
    LEAF(0x41bf20, "game: count characters"),
    LEAF(0x41bf40, "game: character by index"),
    LEAF(0x41bf70, "game: character by name"),
    LEAF(0x41bfb0, "game: count vehicle types"),
    LEAF(0x41bfd0, "game: vehicle type by index"),
    LEAF(0x41c000, "game: vehicle type by name"),
    LEAF(0x41c040, "game: count package types"),
    LEAF(0x41c070, "game: package type by index"),
    LEAF(0x41c0a0, "game: package type by name"),
    LEAF(0x41c0e0, "game: count free package types"),
    LEAF(0x41c130, "game: free package type by index"),
    LEAF(0x42cc10, "town: count cars"),
    LEAF(0x42cc30, "town: car by id"),
    LEAF(0x42cc60, "town: find car"),
    LEAF(0x42cc90, "town: count package bodies"),
    LEAF(0x42ccd0, "town: count list +0x194"),
    LEAF(0x42cd00, "town: count spawn points"),
    LEAF(0x42cd30, "town: spawn point by index"),
    LEAF(0x42cd60, "town: count pickup points"),
    LEAF(0x42cd90, "town: pickup point by index"),
    LEAF(0x42cdc0, "town: pickup point by name"),
    LEAF(0x42ce20, "town: drop point by name"),
    LEAF(0x42ce80, "town: count AI points"),
    LEAF(0x42ceb0, "town: next body"),
    LEAF(0x42ced0, "town: next car"),
    LEAF(0x42cef0, "town: next spawn point"),
    LEAF(0x42cf10, "town: next pickup point"),
    LEAF(0x42cf30, "town: next of list +0x194"),
    LEAF(0x42cf50, "town: next drop point"),
    LEAF(0x42cf70, "town: next fuel point"),
    LEAF(0x42cf90, "town: next package body"),
    LEAF(0x430010, "marker: room"),
    LEAF(0x430020, "marker: name"),
    LEAF(0x430040, "marker: placement"),
    LEAF(0x4300a0, "marker: position"),
    LEAF(0x430330, "pickup point: allowed"),
    LEAF(0x430390, "pickup point: denied"),
    LEAF(0x430650, "drop point: allowed"),
    LEAF(0x4306b0, "drop point: denied (inverted)"),
    LEAF(0x42b1e0, "player: is local"),
    LEAF(0x42b200, "player: is run here"),
    LEAF(0x42b240, "player: +0x48 > 0"),
    LEAF(0x42b250, "player: set +0x48 and broadcast"),
    LEAF(0x42b2a0, "player: name"),
    LEAF(0x42b2b0, "player: character name"),
    LEAF(0x42b2d0, "player: vehicle type name"),
    LEAF(0x40ec10, "settings: is locked"),
    LEAF(0x40eda0, "settings: get +0x24"),
    LEAF(0x40edb0, "settings: set +0x24"),
    LEAF(0x40ede0, "settings: get +0x28"),
    LEAF(0x40edf0, "settings: set +0x28"),
    LEAF(0x40ee00, "settings: get +0x2c"),
    LEAF(0x40ee10, "settings: set +0x2c"),
    LEAF(0x40edc0, "settings: get +0x30"),
    LEAF(0x40edd0, "settings: set +0x30"),
    LEAF(0x40ee20, "settings: get +0x31"),
    LEAF(0x40ee30, "settings: set +0x31"),
    LEAF(0x411540, "language: table constructor"),
    LEAF(0x411580, "language: free"),
    LEAF(0x4115e0, "language: load .lang"),
    LEAF(0x411850, "language: string by id"),
    LEAF(0x411880, "language: entry constructor"),
    LEAF(0x40f680, "message: constructor"),
    LEAF(0x40f6a0, "message: deliver"),
    LEAF(0x40f6d0, "message: send"),
    LEAF(0x40f780, "message: broadcast (host)"),
    LEAF(0x40f830, "message: send to a player (host)"),
    LEAF(0x40f8c0, "message: send to the host"),
    LEAF(0x40f950, "message: player info"),
    LEAF(0x40f9d0, "message: car state"),
};
#undef LEAF
