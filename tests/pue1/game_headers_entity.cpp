// pux-game-headers-check, area entity: the Entity / Task / PhysicsBody bases
// and the players compile natively and their float instances link.
#include "game/entity.h"
#include "game/player.h"
#include "game/game.h"

template PhSphere* pux::pue1::game::body_sphere<float>(void*, PhSphere*);
template void pux::pue1::game::body_contact<float>(void*, PhCollidedPolyList*);
template void pux::pue1::game::body_move<float>(void*, const CcCoord3d*);
template float pux::pue1::game::spawn_distance<float>(void*);
template void pux::pue1::game::game_message_0x41cd80<float>(pux::pue1::game::Game*, pux::pue1::game::u8*);
