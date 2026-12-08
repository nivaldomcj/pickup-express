// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/entity.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 36 of PT-BR's 36.
// Substitutes of the area entity (src/game/entity.h, player.h): the Entity,
// Task and PhysicsBody bases with the body's slots, the players, the game's
// message handler for no object and the spawn distance. Included inside
// pxgame.cpp's unnamed namespace: our headers are included outside it.
}  // namespace
#include "game/entity.h"
#include "game/player.h"
namespace {

using namespace pux::pue1::game;

void* PUX_THISCALL e_0x431170(void* o, Game* g, u32 id) { return entity_ctor(o, g, id); }
void* PUX_THISCALL e_0x4311d0(void* o, int f) { return entity_vdelete(o, f); }
void PUX_THISCALL e_0x431220(void* o) { entity_dtor(o); }
void* PUX_THISCALL e_0x42be80(void* o, Game* g, u32 id) { return task_ctor(o, g, id); }
void* PUX_THISCALL e_0x42bf10(void* o, int f) { return task_vdelete(o, f); }
void PUX_THISCALL e_0x42bf60(void* o) { task_dtor(o); }
void* PUX_THISCALL e_0x411420(void* o, Game* g, u32 id, const Spawn* s) { return body_ctor(o, g, id, s); }
void* PUX_THISCALL e_0x4116c0(void* o, int f) { return body_vdelete(o, f); }
void PUX_THISCALL e_0x411720(void* o) { body_dtor(o); }
void PUX_THISCALL e_0x411560(void* o) { nop_0x411560(o); }
void PUX_THISCALL e_0x411920(void* o, u32 a, u32 b) { nop_0x411920(o, a, b); }
void PUX_THISCALL e_0x411930(void* o, u32 a) { nop_0x411930(o, a); }
void* PUX_THISCALL e_0x4116b0(void* o) { return ret0_0x4116b0(o); }
void PUX_THISCALL e_0x411780(void* o, const Spawn* s) { body_place(o, s); }
CcPosition* PUX_THISCALL e_0x411570(void* o, CcPosition* r) { return body_position(o, r); }
CcPosition* PUX_THISCALL e_0x4115a0(void* o) { return body_position_ref(o); }
CcMatrixRot* PUX_THISCALL e_0x4115b0(void* o, CcMatrixRot* r) { return body_rotation(o, r); }
PhOBB* PUX_THISCALL e_0x4115d0(void* o, PhOBB* r) { return body_obb_copy(o, r); }
PhSphere* PUX_THISCALL e_0x4117e0(void* o, PhSphere* r) { return body_sphere<long double>(o, r); }
CcCoord3d* PUX_THISCALL e_0x411670(void* o, CcCoord3d* r) { return body_velocity(o, r); }
float PUX_THISCALL e_0x4116a0(void* o) { return body_mass(o); }
void PUX_THISCALL e_0x411940(void* o, PhCollidedPolyList* l) { body_contact<long double>(o, l); }
void PUX_THISCALL e_0x4118c0(void* o, const CcCoord3d* v) { body_move<long double>(o, v); }

void* PUX_THISCALL e_0x42afc0(void* p, Game* g, const char* n, u32 id) { return player_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42b180(void* p, int f) { return player_vdelete(p, f); }
void PUX_THISCALL e_0x42b1a0(void* p) { player_dtor(p); }
void PUX_THISCALL e_0x42b260(void* p, u8* m) { player_set_info(p, m); }
bool PUX_THISCALL e_0x42b540(void* p, const char* n) { return player_set_character(p, n); }
bool PUX_THISCALL e_0x42b5e0(void* p, const char* n) { return player_set_vehicle_type(p, n); }
bool PUX_THISCALL e_0x42b680(void* p, const char* n) { return player_set_name(p, n); }
void PUX_THISCALL e_0x42b7a0(void* p) { player_broadcast(p); }
void PUX_THISCALL e_0x42b820(void* p) { player_money_message(p); }
void* PUX_THISCALL e_0x42b890(void* p, Game* g, const char* n, u32 id) { return human_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42b8f0(void* p, int f) { return human_vdelete(p, f); }
void PUX_THISCALL e_0x41cd80(Game* g, u8* m) { game_message_0x41cd80<long double>(g, m); }
// The distance stays in ST(0) unrounded: returned as long double (80-bit).
long double PUX_THISCALL e_0x430250(void* s) { return spawn_distance<long double>(s); }

#define E(a, what) {a, reinterpret_cast<void*>(&e_##a), what}
const Entry kTable_entity[] = {
    E(0x431170, "Entity ctor"),
    E(0x4311d0, "Entity delete"),
    E(0x431220, "Entity dtor"),
    E(0x42be80, "Task ctor"),
    E(0x42bf10, "Task delete"),
    E(0x42bf60, "Task dtor"),
    E(0x411420, "PhysicsBody ctor"),
    E(0x4116c0, "PhysicsBody delete"),
    E(0x411720, "PhysicsBody dtor"),
    E(0x411560, "no-op (ret)"),
    E(0x411920, "no-op (ret 8)"),
    E(0x411930, "no-op (ret 4)"),
    E(0x4116b0, "return 0"),
    E(0x411780, "body place"),
    E(0x411570, "body position"),
    E(0x4115a0, "body position ref"),
    E(0x4115b0, "body rotation"),
    E(0x4115d0, "body OBB"),
    E(0x4117e0, "body sphere"),
    E(0x411670, "body velocity"),
    E(0x4116a0, "body mass"),
    E(0x411940, "body contact"),
    E(0x4118c0, "body move"),
    E(0x42afc0, "Player ctor"),
    E(0x42b180, "Player delete"),
    E(0x42b1a0, "Player dtor"),
    E(0x42b260, "Player set info"),
    E(0x42b540, "Player set character"),
    E(0x42b5e0, "Player set vehicle type"),
    E(0x42b680, "Player set name"),
    E(0x42b7a0, "Player broadcast"),
    E(0x42b820, "Player money message"),
    E(0x42b890, "HumanPlayer ctor"),
    E(0x42b8f0, "HumanPlayer delete"),
    E(0x41cd80, "game message (spawn)"),
    E(0x430250, "spawn distance"),
};
#undef E
