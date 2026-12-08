// PUE1's substitutes from pxgame.cpp's own table of PT-BR's (the clock, the frame tick and
// their first helpers; ROADMAP 10.4.5): the ones reviewed for PUE1 and ready (their
// callees reviewed: tools/re/pue1_ready.py). The frame tick and the clock's tick come
// when everything under them is.
}  // namespace
#include "game/clock.h"
#include "game/modes.h"
namespace {

void PUX_THISCALL s_0x41c6b0(Game* g) { clock_reset(g); }
void PUX_THISCALL s_0x428e20(void* o) { obj_0x428e20(o); }
void PUX_THISCALL s_0x408930(void* o) { obj_0x408930(o); }
void PUX_THISCALL s_0x4288e0(Game* g) { game_0x4288e0(g); }

const Entry kTable_core[] = {
    {0x41c6b0, reinterpret_cast<void*>(&s_0x41c6b0), "clock reset"},
    {0x428e20, reinterpret_cast<void*>(&s_0x428e20), "frontend object +0x50 = 0"},
    {0x408930, reinterpret_cast<void*>(&s_0x408930), "free list +0x78"},
    {0x4288e0, reinterpret_cast<void*>(&s_0x4288e0), "release frontend images"},
};
