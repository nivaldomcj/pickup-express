// Substitutes of the area entity (src/game/entity.h, player.h): the Entity,
// Task and PhysicsBody bases with the body's slots, the players, the game's
// message handler for no object and the spawn distance. Included inside
// pxgame.cpp's unnamed namespace: our headers are included outside it.
}  // namespace
#include "game/entity.h"
#include "game/player.h"
namespace {

using namespace pux::game;

void* PUX_THISCALL e_0x432580(void* o, Game* g, u32 id) { return entity_ctor(o, g, id); }
void* PUX_THISCALL e_0x4325e0(void* o, int f) { return entity_vdelete(o, f); }
void PUX_THISCALL e_0x432630(void* o) { entity_dtor(o); }
void* PUX_THISCALL e_0x42cd90(void* o, Game* g, u32 id) { return task_ctor(o, g, id); }
void* PUX_THISCALL e_0x42ce20(void* o, int f) { return task_vdelete(o, f); }
void PUX_THISCALL e_0x42ce70(void* o) { task_dtor(o); }
void* PUX_THISCALL e_0x4111c0(void* o, Game* g, u32 id, const Spawn* s) { return body_ctor(o, g, id, s); }
void* PUX_THISCALL e_0x411440(void* o, int f) { return body_vdelete(o, f); }
void PUX_THISCALL e_0x4114a0(void* o) { body_dtor(o); }
void PUX_THISCALL e_0x411300(void* o) { nop_0x411300(o); }
void PUX_THISCALL e_0x4116a0(void* o, u32 a, u32 b) { nop_0x4116a0(o, a, b); }
void PUX_THISCALL e_0x4116b0(void* o, u32 a) { nop_0x4116b0(o, a); }
void* PUX_THISCALL e_0x42bee0(void* o) { return ret0_0x42bee0(o); }
void PUX_THISCALL e_0x411500(void* o, const Spawn* s) { body_place(o, s); }
CcPosition* PUX_THISCALL e_0x411310(void* o, CcPosition* r) { return body_position(o, r); }
CcPosition* PUX_THISCALL e_0x42ba40(void* o) { return body_position_ref(o); }
CcMatrixRot* PUX_THISCALL e_0x411340(void* o, CcMatrixRot* r) { return body_rotation(o, r); }
PhOBB* PUX_THISCALL e_0x411360(void* o, PhOBB* r) { return body_obb_copy(o, r); }
PhSphere* PUX_THISCALL e_0x411560(void* o, PhSphere* r) { return body_sphere<long double>(o, r); }
CcCoord3d* PUX_THISCALL e_0x411400(void* o, CcCoord3d* r) { return body_velocity(o, r); }
float PUX_THISCALL e_0x411430(void* o) { return body_mass(o); }
void PUX_THISCALL e_0x4116c0(void* o, PhCollidedPolyList* l) { body_contact<long double>(o, l); }
void PUX_THISCALL e_0x411640(void* o, const CcCoord3d* v) { body_move<long double>(o, v); }

void* PUX_THISCALL e_0x42bd20(void* p, Game* g, const char* n, u32 id) { return player_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42bef0(void* p, int f) { return player_vdelete(p, f); }
void PUX_THISCALL e_0x42bf10(void* p) { player_dtor(p); }
void PUX_THISCALL e_0x42bfd0(void* p, u8* m) { player_set_info(p, m); }
bool PUX_THISCALL e_0x42c290(void* p, const char* n) { return player_set_character(p, n); }
bool PUX_THISCALL e_0x42c330(void* p, const char* n) { return player_set_vehicle_type(p, n); }
bool PUX_THISCALL e_0x42c3d0(void* p, const char* n) { return player_set_name(p, n); }
void PUX_THISCALL e_0x42c4f0(void* p) { player_broadcast(p); }
void PUX_THISCALL e_0x42c570(void* p) { player_money_message(p); }
void* PUX_THISCALL e_0x42c5e0(void* p, Game* g, const char* n, u32 id) { return human_ctor(p, g, n, id); }
void* PUX_THISCALL e_0x42c640(void* p, int f) { return human_vdelete(p, f); }
void PUX_THISCALL e_0x41d470(Game* g, u8* m) { game_message_0x41d470<long double>(g, m); }
// The distance stays in ST(0) unrounded: returned as long double (80-bit).
long double PUX_THISCALL e_0x431680(void* s) { return spawn_distance<long double>(s); }

#define E(a, what) {a, reinterpret_cast<void*>(&e_##a), what}
const Entry kTable_entity[] = {
    E(0x432580, "Entity ctor"),
    E(0x4325e0, "Entity delete"),
    E(0x432630, "Entity dtor"),
    E(0x42cd90, "Task ctor"),
    E(0x42ce20, "Task delete"),
    E(0x42ce70, "Task dtor"),
    E(0x4111c0, "PhysicsBody ctor"),
    E(0x411440, "PhysicsBody delete"),
    E(0x4114a0, "PhysicsBody dtor"),
    E(0x411300, "no-op (ret)"),
    E(0x4116a0, "no-op (ret 8)"),
    E(0x4116b0, "no-op (ret 4)"),
    E(0x42bee0, "return 0"),
    E(0x411500, "body place"),
    E(0x411310, "body position"),
    E(0x42ba40, "body position ref"),
    E(0x411340, "body rotation"),
    E(0x411360, "body OBB"),
    E(0x411560, "body sphere"),
    E(0x411400, "body velocity"),
    E(0x411430, "body mass"),
    E(0x4116c0, "body contact"),
    E(0x411640, "body move"),
    E(0x42bd20, "Player ctor"),
    E(0x42bef0, "Player delete"),
    E(0x42bf10, "Player dtor"),
    E(0x42bfd0, "Player set info"),
    E(0x42c290, "Player set character"),
    E(0x42c330, "Player set vehicle type"),
    E(0x42c3d0, "Player set name"),
    E(0x42c4f0, "Player broadcast"),
    E(0x42c570, "Player money message"),
    E(0x42c5e0, "HumanPlayer ctor"),
    E(0x42c640, "HumanPlayer delete"),
    E(0x41d470, "game message (spawn)"),
    E(0x431680, "spawn distance"),
};
#undef E
