// The menu area's headers (src/game/menu.h, frontend.h) compile natively and
// their float instances link (pux-game-headers-check; no main here).
#include "game/frontend.h"
#include "game/menu.h"
#include "game/game.h"

namespace pux::pue1::game {
template void* menu_ctor_0x4298b0<float>(void*, GtDevice*, void*, const char*);
template void menu_draw_0x429a40<float>(void*, float, float, float, float);
template void menu_key_0x429c20<float>(void*, void*);
template float menuitem_width_0x42a330<float>(void*);
template float menuitem_height_0x42a350<float>(void*);
template void* menutext_ctor_0x42a470<float>(void*, void*, const char*, u32);
// FLOAT-INSTANCES
}  // namespace pux::pue1::game
