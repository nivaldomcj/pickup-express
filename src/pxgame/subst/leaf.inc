// Substitutes for the leaf helpers, the language file and the game messages
// (src/game/leaf.h, lang.h, messages.h). Included inside pxgame.cpp's
// anonymous namespace: the headers are included outside it.
}  // namespace
#include "game/lang.h"
#include "game/leaf.h"
#include "game/messages.h"
namespace {

// ---- game object 0x41c460-0x41cb60 ----
void PUX_THISCALL s_0x41c460(Game* g, u32 s) { game_request_state_0x41c460(g, s); }
void PUX_THISCALL s_0x41c470(Game* g, u32 s) { game_request_sub_0x41c470(g, s); }
void PUX_THISCALL s_0x41c490(Game* g, u32 s) { game_request_sub2_0x41c490(g, s); }
u8* PUX_THISCALL s_0x41c4b0(Game* g) { return game_rank_0x41c4b0(g); }
u8* PUX_THISCALL s_0x41c540(Game* g) { return game_rank_0x41c540(g); }
u8* PUX_THISCALL s_0x41c5d0(Game* g) { return game_race_order_0x41c5d0<long double>(g); }
u8* PUX_THISCALL s_0x41c7a0(Game* g) { return game_rank_0x41c7a0(g); }
u8* PUX_THISCALL s_0x41c830(Game* g, u8* p) { return game_next_player_0x41c830(g, p); }
u8* PUX_THISCALL s_0x41c850(Game* g, u8* p) { return game_next_human_0x41c850(g, p); }
u8* PUX_THISCALL s_0x41c880(Game* g, u8* p) { return game_next_driver_0x41c880(g, p); }
u8* PUX_THISCALL s_0x41c8a0(Game* g, u8* p) { return game_next_character_0x41c8a0(g, p); }
u8* PUX_THISCALL s_0x41c8c0(Game* g, u8* p) { return game_next_vehicle_type_0x41c8c0(g, p); }
u8* PUX_THISCALL s_0x41c8e0(Game* g, u8* p) { return game_next_town_0x41c8e0(g, p); }
u32 PUX_THISCALL s_0x41c900(Game* g) { return game_count_players_0x41c900(g); }
u8* PUX_THISCALL s_0x41c920(Game* g, u32 id) { return game_object_by_id_0x41c920(g, id); }
u32 PUX_THISCALL s_0x41c950(Game* g) { return game_count_characters_0x41c950(g); }
u8* PUX_THISCALL s_0x41c970(Game* g, int32_t i) { return game_character_0x41c970(g, i); }
u8* PUX_THISCALL s_0x41c9a0(Game* g, const char* n) { return game_find_character_0x41c9a0(g, n); }
u32 PUX_THISCALL s_0x41c9e0(Game* g) { return game_count_vehicle_types_0x41c9e0(g); }
u8* PUX_THISCALL s_0x41ca00(Game* g, int32_t i) { return game_vehicle_type_0x41ca00(g, i); }
u8* PUX_THISCALL s_0x41ca30(Game* g, const char* n) { return game_find_vehicle_type_0x41ca30(g, n); }
u32 PUX_THISCALL s_0x41ca70(Game* g) { return game_count_package_types_0x41ca70(g); }
u8* PUX_THISCALL s_0x41caa0(Game* g, u32 i) { return game_package_type_0x41caa0(g, i); }
u8* PUX_THISCALL s_0x41cad0(Game* g, const char* n) { return game_find_package_type_0x41cad0(g, n); }
u32 PUX_THISCALL s_0x41cb10(Game* g) { return game_count_free_package_types_0x41cb10(g); }
u8* PUX_THISCALL s_0x41cb60(Game* g, u32 i) { return game_free_package_type_0x41cb60(g, i); }

// ---- town 0x42ded0-0x42e250 ----
u32 PUX_THISCALL s_0x42ded0(void* t) { return town_count_cars_0x42ded0(t); }
u8* PUX_THISCALL s_0x42def0(void* t, u32 id) { return town_car_by_id_0x42def0(t, id); }
u8* PUX_THISCALL s_0x42df20(void* t) { return town_find_car_0x42df20(t); }
u32 PUX_THISCALL s_0x42df50(void* t) { return town_count_packages_0x42df50(t); }
u32 PUX_THISCALL s_0x42df90(void* t) { return town_count_0x42df90(t); }
u32 PUX_THISCALL s_0x42dfc0(void* t) { return town_count_spawns_0x42dfc0(t); }
u8* PUX_THISCALL s_0x42dff0(void* t, int32_t i) { return town_spawn_0x42dff0(t, i); }
u32 PUX_THISCALL s_0x42e020(void* t) { return town_count_pickups_0x42e020(t); }
u8* PUX_THISCALL s_0x42e050(void* t, int32_t i) { return town_pickup_0x42e050(t, i); }
u8* PUX_THISCALL s_0x42e080(void* t, const char* n) { return town_find_pickup_0x42e080(t, n); }
u8* PUX_THISCALL s_0x42e0e0(void* t, const char* n) { return town_find_drop_0x42e0e0(t, n); }
u32 PUX_THISCALL s_0x42e140(void* t) { return town_count_ai_points_0x42e140(t); }
u8* PUX_THISCALL s_0x42e170(void* t, u8* p) { return town_next_body_0x42e170(t, p); }
u8* PUX_THISCALL s_0x42e190(void* t, u8* p) { return town_next_car_0x42e190(t, p); }
u8* PUX_THISCALL s_0x42e1b0(void* t, u8* p) { return town_next_spawn_0x42e1b0(t, p); }
u8* PUX_THISCALL s_0x42e1d0(void* t, u8* p) { return town_next_pickup_0x42e1d0(t, p); }
u8* PUX_THISCALL s_0x42e1f0(void* t, u8* p) { return town_next_0x42e1f0(t, p); }
u8* PUX_THISCALL s_0x42e210(void* t, u8* p) { return town_next_drop_0x42e210(t, p); }
u8* PUX_THISCALL s_0x42e230(void* t, u8* p) { return town_next_fuel_0x42e230(t, p); }
u8* PUX_THISCALL s_0x42e250(void* t, u8* p) { return town_next_package_0x42e250(t, p); }

// ---- markers ----
CcRoom* PUX_THISCALL s_0x431540(void* m) { return marker_room_0x431540(m); }
char* PUX_THISCALL s_0x431550(void* m) { return marker_name_0x431550(m); }
bool PUX_THISCALL s_0x431570(void* m, void* out) { return marker_place_0x431570(m, out); }
CcCoord3d* PUX_THISCALL s_0x4315d0(void* m) { return marker_pos_0x4315d0(m); }
bool PUX_THISCALL s_0x431860(void* m, void* t) { return pickup_allows_0x431860(m, t); }
bool PUX_THISCALL s_0x4318c0(void* m, void* t) { return pickup_denies_0x4318c0(m, t); }
bool PUX_THISCALL s_0x431b80(void* m, void* t) { return drop_allows_0x431b80(m, t); }
bool PUX_THISCALL s_0x431be0(void* m, void* t) { return drop_denies_0x431be0(m, t); }

// ---- players ----
bool PUX_THISCALL s_0x42c180(void* p) { return player_is_local_0x42c180(p); }
bool PUX_THISCALL s_0x42c1a0(void* p) { return player_is_here_0x42c1a0(p); }
u32 PUX_THISCALL s_0x42c1e0(void* p) { return player_finished_0x42c1e0(p); }  // xor eax; setg al
void PUX_THISCALL s_0x42c1f0(void* p, u32 v) { player_set_48_0x42c1f0(p, v); }
char* PUX_THISCALL s_0x42c240(void* p) { return player_name_0x42c240(p); }
char* PUX_THISCALL s_0x42c250(void* p) { return player_character_name_0x42c250(p); }
char* PUX_THISCALL s_0x42c270(void* p) { return player_vehicle_name_0x42c270(p); }

// ---- settings ----
// cdecl (settings, format, ...): eax 0 or 1 (xor eax; setne al).
u32 PUX_CDECL s_0x40ef00(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    const bool r = config_is_locked_0x40ef00(c, fmt, ap);
    __builtin_va_end(ap);
    return r;
}
u32 PUX_THISCALL s_0x40f330(void* c) { return config_get_24_0x40f330(c); }
void PUX_THISCALL s_0x40f340(void* c, u32 v) { config_set_24_0x40f340(c, v); }
float PUX_THISCALL s_0x40f350(void* c) { return config_get_28_0x40f350(c); }
void PUX_THISCALL s_0x40f360(void* c, u32 v) { at<u32>(c, 0x28) = v; }  // the argument's dword, as config_set_28
float PUX_THISCALL s_0x40f370(void* c) { return config_get_2c_0x40f370(c); }
void PUX_THISCALL s_0x40f380(void* c, u32 v) { at<u32>(c, 0x2c) = v; }
u8 PUX_THISCALL s_0x40f390(void* c) { return config_get_30_0x40f390(c); }
void PUX_THISCALL s_0x40f3a0(void* c, u8 v) { config_set_30_0x40f3a0(c, v); }
u8 PUX_THISCALL s_0x40f3b0(void* c) { return config_get_31_0x40f3b0(c); }
void PUX_THISCALL s_0x40f3c0(void* c, u8 v) { config_set_31_0x40f3c0(c, v); }

// ---- language file ----
void* PUX_THISCALL s_0x411840(void* t, const char* n) { return lang_init_0x411840(t, n); }
void PUX_THISCALL s_0x411880(void* t) { lang_free_0x411880(t); }
bool PUX_THISCALL s_0x4118e0(void* t, const char* path) { return lang_load_0x4118e0(t, path); }
char* PUX_THISCALL s_0x411b50(void* t, u32 id) { return lang_get_0x411b50(t, id); }
void* PUX_THISCALL s_0x411b80(void* e, void* t, u32 id, const char* s) { return lang_entry_0x411b80(e, t, id, s); }

// ---- game messages ----
void* PUX_THISCALL s_0x40f970(void* m, u32 a, u32 type) {  // returns the message (mov eax, ecx)
    msg_init(m, a, type);
    return m;
}
void PUX_THISCALL s_0x40f990(void* m, Game* g) { msg_deliver_0x40f990(m, g); }
void PUX_THISCALL s_0x40f9c0(void* m, u32 to, u32 flag) { msg_send(m, to, flag); }
void PUX_THISCALL s_0x40fa70(void* m, Game* g, u32 flag) { msg_broadcast_0x40fa70(m, g, flag); }
void PUX_THISCALL s_0x40fb20(void* m, Game* g, void* p, u32 flag) { msg_send_to_0x40fb20(m, g, p, flag); }
void PUX_THISCALL s_0x40fbb0(void* m, Game* g, u32 flag) { msg_send_host_0x40fbb0(m, g, flag); }
void PUX_THISCALL s_0x40fc40(void* m, void* p) { msg_player_info_0x40fc40(m, p); }
void PUX_THISCALL s_0x40fcc0(void* m, void* b) { msg_body_state_0x40fcc0<long double>(m, b); }

#define LEAF(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_leaf[] = {
    LEAF(0x41c460, "game: request state"),
    LEAF(0x41c470, "game: request sub-state +0x288"),
    LEAF(0x41c490, "game: request sub-state +0x28c"),
    LEAF(0x41c4b0, "game: players by +0x4c"),
    LEAF(0x41c540, "game: players by +0x48"),
    LEAF(0x41c5d0, "game: race order"),
    LEAF(0x41c7a0, "game: players by +0x54"),
    LEAF(0x41c830, "game: next player"),
    LEAF(0x41c850, "game: next human player"),
    LEAF(0x41c880, "game: next driver"),
    LEAF(0x41c8a0, "game: next character"),
    LEAF(0x41c8c0, "game: next vehicle type"),
    LEAF(0x41c8e0, "game: next town"),
    LEAF(0x41c900, "game: count players"),
    LEAF(0x41c920, "game: object by id"),
    LEAF(0x41c950, "game: count characters"),
    LEAF(0x41c970, "game: character by index"),
    LEAF(0x41c9a0, "game: character by name"),
    LEAF(0x41c9e0, "game: count vehicle types"),
    LEAF(0x41ca00, "game: vehicle type by index"),
    LEAF(0x41ca30, "game: vehicle type by name"),
    LEAF(0x41ca70, "game: count package types"),
    LEAF(0x41caa0, "game: package type by index"),
    LEAF(0x41cad0, "game: package type by name"),
    LEAF(0x41cb10, "game: count free package types"),
    LEAF(0x41cb60, "game: free package type by index"),
    LEAF(0x42ded0, "town: count cars"),
    LEAF(0x42def0, "town: car by id"),
    LEAF(0x42df20, "town: find car"),
    LEAF(0x42df50, "town: count package bodies"),
    LEAF(0x42df90, "town: count list +0x194"),
    LEAF(0x42dfc0, "town: count spawn points"),
    LEAF(0x42dff0, "town: spawn point by index"),
    LEAF(0x42e020, "town: count pickup points"),
    LEAF(0x42e050, "town: pickup point by index"),
    LEAF(0x42e080, "town: pickup point by name"),
    LEAF(0x42e0e0, "town: drop point by name"),
    LEAF(0x42e140, "town: count AI points"),
    LEAF(0x42e170, "town: next body"),
    LEAF(0x42e190, "town: next car"),
    LEAF(0x42e1b0, "town: next spawn point"),
    LEAF(0x42e1d0, "town: next pickup point"),
    LEAF(0x42e1f0, "town: next of list +0x194"),
    LEAF(0x42e210, "town: next drop point"),
    LEAF(0x42e230, "town: next fuel point"),
    LEAF(0x42e250, "town: next package body"),
    LEAF(0x431540, "marker: room"),
    LEAF(0x431550, "marker: name"),
    LEAF(0x431570, "marker: placement"),
    LEAF(0x4315d0, "marker: position"),
    LEAF(0x431860, "pickup point: allowed"),
    LEAF(0x4318c0, "pickup point: denied"),
    LEAF(0x431b80, "drop point: allowed"),
    LEAF(0x431be0, "drop point: denied (inverted)"),
    LEAF(0x42c180, "player: is local"),
    LEAF(0x42c1a0, "player: is run here"),
    LEAF(0x42c1e0, "player: +0x48 > 0"),
    LEAF(0x42c1f0, "player: set +0x48 and broadcast"),
    LEAF(0x42c240, "player: name"),
    LEAF(0x42c250, "player: character name"),
    LEAF(0x42c270, "player: vehicle type name"),
    LEAF(0x40ef00, "settings: is locked"),
    LEAF(0x40f330, "settings: get +0x24"),
    LEAF(0x40f340, "settings: set +0x24"),
    LEAF(0x40f350, "settings: get +0x28"),
    LEAF(0x40f360, "settings: set +0x28"),
    LEAF(0x40f370, "settings: get +0x2c"),
    LEAF(0x40f380, "settings: set +0x2c"),
    LEAF(0x40f390, "settings: get +0x30"),
    LEAF(0x40f3a0, "settings: set +0x30"),
    LEAF(0x40f3b0, "settings: get +0x31"),
    LEAF(0x40f3c0, "settings: set +0x31"),
    LEAF(0x411840, "language: table constructor"),
    LEAF(0x411880, "language: free"),
    LEAF(0x4118e0, "language: load .lang"),
    LEAF(0x411b50, "language: string by id"),
    LEAF(0x411b80, "language: entry constructor"),
    LEAF(0x40f970, "message: constructor"),
    LEAF(0x40f990, "message: deliver"),
    LEAF(0x40f9c0, "message: send"),
    LEAF(0x40fa70, "message: broadcast (host)"),
    LEAF(0x40fb20, "message: send to a player (host)"),
    LEAF(0x40fbb0, "message: send to the host"),
    LEAF(0x40fc40, "message: player info"),
    LEAF(0x40fcc0, "message: car state"),
};
#undef LEAF
