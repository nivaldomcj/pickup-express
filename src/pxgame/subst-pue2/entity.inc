// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/entity.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 36 of PT-BR's 36.
// Substitutes of the area entity (src/game/entity.h, player.h): the Entity,
// Task and PhysicsBody bases with the body's slots, the players, the game's
// message handler for no object and the spawn distance. Included inside
// pxgame.cpp's unnamed namespace: our headers are included outside it.
}  // namespace
#include "game/entity.h"
#include "game/player.h"
namespace {

using namespace pux::pue2::game;

void* PUX_THISCALL e_0x431030(void* o, Game* g, u32 id) { return entity_ctor(o, g, id); }
void* PUX_THISCALL e_0x431090(void* o, int f) { return entity_vdelete(o, f); }
void PUX_THISCALL e_0x4310e0(void* o) { entity_dtor(o); }
void* PUX_THISCALL e_0x42bc00(void* o, Game* g, u32 id) { return task_ctor(o, g, id); }
void* PUX_THISCALL e_0x42bc90(void* o, int f) { return task_vdelete(o, f); }
void PUX_THISCALL e_0x42bce0(void* o) { task_dtor(o); }
void* PUX_THISCALL e_0x410ed0(void* o, Game* g, u32 id, const Spawn* s) { return body_ctor(o, g, id, s); }
void* PUX_THISCALL e_0x411150(void* o, int f) { return body_vdelete(o, f); }
void PUX_THISCALL e_0x4111b0(void* o) { body_dtor(o); }
void PUX_THISCALL e_0x411010(void* o) { nop_0x411010(o); }
void PUX_THISCALL e_0x4113b0(void* o, u32 a, u32 b) { nop_0x4113b0(o, a, b); }
void PUX_THISCALL e_0x42cfb0(void* o, u32 a) { nop_0x42cfb0(o, a); }
void* PUX_THISCALL e_0x40a670(void* o) { return ret0_0x40a670(o); }
void PUX_THISCALL e_0x411210(void* o, const Spawn* s) { body_place(o, s); }
CcPosition* PUX_THISCALL e_0x411020(void* o, CcPosition* r) { return body_position(o, r); }
CcPosition* PUX_THISCALL e_0x42aab0(void* o) { return body_position_ref(o); }
CcMatrixRot* PUX_THISCALL e_0x411050(void* o, CcMatrixRot* r) { return body_rotation(o, r); }
PhOBB* PUX_THISCALL e_0x411070(void* o, PhOBB* r) { return body_obb_copy(o, r); }
PhSphere* PUX_THISCALL e_0x411270(void* o, PhSphere* r) { return body_sphere<long double>(o, r); }
CcCoord3d* PUX_THISCALL e_0x411110(void* o, CcCoord3d* r) { return body_velocity(o, r); }
float PUX_THISCALL e_0x411140(void* o) { return body_mass(o); }
void PUX_THISCALL e_0x4113c0(void* o, PhCollidedPolyList* l) { body_contact<long double>(o, l); }
void PUX_THISCALL e_0x411350(void* o, const CcCoord3d* v) { body_move<long double>(o, v); }

void* PUX_THISCALL e_0x42ad90(void* p, Game* g, const char* n, u32 id) { return player_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42af50(void* p, int f) { return player_vdelete(p, f); }
void PUX_THISCALL e_0x42af70(void* p) { player_dtor(p); }
void PUX_THISCALL e_0x42b030(void* p, u8* m) { player_set_info(p, m); }
bool PUX_THISCALL e_0x42b2f0(void* p, const char* n) { return player_set_character(p, n); }
bool PUX_THISCALL e_0x42b390(void* p, const char* n) { return player_set_vehicle_type(p, n); }
bool PUX_THISCALL e_0x42b430(void* p, const char* n) { return player_set_name(p, n); }
void PUX_THISCALL e_0x42b550(void* p) { player_broadcast(p); }
void PUX_THISCALL e_0x42b5d0(void* p) { player_money_message(p); }
void* PUX_THISCALL e_0x42b640(void* p, Game* g, const char* n, u32 id) { return human_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42b6a0(void* p, int f) { return human_vdelete(p, f); }
void PUX_THISCALL e_0x41ca40(Game* g, u8* m) { game_message_0x41ca40<long double>(g, m); }
// The distance stays in ST(0) unrounded: returned as long double (80-bit).
long double PUX_THISCALL e_0x430150(void* s) { return spawn_distance<long double>(s); }

#define E(a, what) {a, reinterpret_cast<void*>(&e_##a), what}
const Entry kTable_entity[] = {
    E(0x431030, "Entity ctor"),
    E(0x431090, "Entity delete"),
    E(0x4310e0, "Entity dtor"),
    E(0x42bc00, "Task ctor"),
    E(0x42bc90, "Task delete"),
    E(0x42bce0, "Task dtor"),
    E(0x410ed0, "PhysicsBody ctor"),
    E(0x411150, "PhysicsBody delete"),
    E(0x4111b0, "PhysicsBody dtor"),
    E(0x411010, "no-op (ret)"),
    E(0x4113b0, "no-op (ret 8)"),
    E(0x42cfb0, "no-op (ret 4)"),
    E(0x40a670, "return 0"),
    E(0x411210, "body place"),
    E(0x411020, "body position"),
    E(0x42aab0, "body position ref"),
    E(0x411050, "body rotation"),
    E(0x411070, "body OBB"),
    E(0x411270, "body sphere"),
    E(0x411110, "body velocity"),
    E(0x411140, "body mass"),
    E(0x4113c0, "body contact"),
    E(0x411350, "body move"),
    E(0x42ad90, "Player ctor"),
    E(0x42af50, "Player delete"),
    E(0x42af70, "Player dtor"),
    E(0x42b030, "Player set info"),
    E(0x42b2f0, "Player set character"),
    E(0x42b390, "Player set vehicle type"),
    E(0x42b430, "Player set name"),
    E(0x42b550, "Player broadcast"),
    E(0x42b5d0, "Player money message"),
    E(0x42b640, "HumanPlayer ctor"),
    E(0x42b6a0, "HumanPlayer delete"),
    E(0x41ca40, "game message (spawn)"),
    E(0x430150, "spawn distance"),
};
#undef E
