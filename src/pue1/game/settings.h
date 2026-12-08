// The settings object and PickupExpress.cfg (docs/formats/pickupexpress-cfg.md),
// ported from the assembly (docs/game/pickup-exe.md, "Settings, records, unlocks &
// cheats"): constructor 0x40e410, load 0x40e570, save 0x40e9e0, the getters
// and setters 0x40f040-0x40f3c0, the locked items 0x40f400 / 0x40f4b0 and the
// records (0x40efc0, constructor 0x40f550). The lock test 0x40ef50 is
// leaf.h's (PUE1 keeps no volumes, input or tutorial in its settings, 0x34
// bytes; its file is C:\Pickup.cfg). Definitions in settings.cpp.
//
// Settings (0x44; the game's +0x74):
//   +0x00 player name  +0x04 character name  +0x08 vehicle name  +0x0c a name
//   ("None" by default)  +0x10 (byte)  +0x14 second name  +0x18 (word)
//   +0x1c second character  +0x20 second vehicle (all _strdup, 0 = default)
//   +0x24 (word, 1)  +0x28 effects volume  +0x2c CD volume (floats, 1.0)
//   +0x30, +0x31 (bytes)  +0x34 the file's path  +0x38 the game
//   +0x3c records (list)  +0x40 locked items (list)
// Record (0x1a0): six entries of 0x40 (+0x00 byte 0, +0x01 driver, +0x11
//   character, +0x21 vehicle (char[16] each), +0x34 rank 5..0, +0x38 points,
//   +0x3c time in 10 us ticks), +0x180 next, +0x184 previous, +0x188 the
//   settings, +0x18c name (char[16]), +0x19c a number (the name and number
//   find it).
// Locked item (0x4c): +0x00 its name (char[64]), +0x40 next, +0x44
//   previous, +0x48 the settings.
#pragma once

#include "game/core.h"

namespace pux::pue1::game {

struct Game;

namespace cfg {
// PUE1 (10.4.5): 0x34 bytes; PT-BR's +0x24..+0x33 (a word, the two volumes, two flags:
// PT-BR's getters and setters 0x40f330-0x40f3c0) are not there, and the path, game,
// records and locks are 0x10 lower. The fields it lacks are past the object until the
// code that uses them is removed (the settings area).
constexpr unsigned kSize = 0x34, kName = 0x0, kCharacter = 0x4, kVehicle = 0x8, kC = 0xc, kB10 = 0x10, kName2 = 0x14, kW18 = 0x18,
                   kCharacter2 = 0x1c, kVehicle2 = 0x20, kW24 = 0x10024, kVolume = 0x10028, kCdVolume = 0x1002c, kB30 = 0x10030,
                   kB31 = 0x10031, kPath = 0x24, kGame = 0x28, kRecords = 0x2c, kLocks = 0x30;
constexpr unsigned kRecordSize = 0x1a0, kRecNext = 0x180, kRecPrev = 0x184, kRecOwner = 0x188, kRecName = 0x18c, kRecNumber = 0x19c;
constexpr unsigned kLockSize = 0x4c, kLockNext = 0x40, kLockPrev = 0x44, kLockOwner = 0x48;
}  // namespace cfg

// 0x40e410 (game, path): the path (_strdup; "Pickup.cfg" when null), the
// game, the rest 0 (PUE1's object ends at +0x34: no PT-BR +0x24 mode, volumes
// or +0x30/+0x31 bytes), then 0x40e490.
void* config_ctor_0x40e410(void* c, Game* g, const char* path);
// 0x40e470: 0x40e490, then the path freed.
void config_dtor_0x40e470(void* c);
// 0x40e490: every record unlinked and deleted, the seven names freed and
// cleared. The locked items are left (never freed).
void config_clear_0x40e490(void* c);
// 0x40e570: reads the file (false when missing, shorter than 0x94 or not
// PCF3). The header's names go to +0x0, +0x4, +0x8, +0xc; +0x14, +0x1c and
// +0x20 get the first player's name, character and vehicle again (header
// +0x4, +0x14, +0x24; the second player's +0x45, +0x5c, +0x6c are never read).
// Records and locked items are added at the head of their lists, so their
// order reverses at every load.
bool config_load_0x40e570(void* c);
// 0x40e9e0: writes the whole file (false when it cannot be created).
bool config_save_0x40e9e0(void* c);
// 0x40efc0 (name, number): the record with that name (_stricmp) and number,
// else a new one (0x40f550) at the head of the list.
void* config_record_0x40efc0(void* c, const char* name, u32 number);

// Getters: a name, or the game's character / vehicle type of that name with
// the defaults "Pop" / "Spike" / the first one.
const char* config_name_0x40f040(void* c);     // +0x0, or "Player"
void* config_vehicle_type_0x40f050(void* c);   // of +0x8, "Pop", the first
void* config_character_0x40f090(void* c);      // of +0x4, "Spike", the first
const char* config_c_0x40f0d0(void* c);        // +0xc, or "None"
const char* config_name2_0x40f0e0(void* c);    // +0x14, +0x0, or "Player"
void* config_vehicle_type2_0x40f100(void* c);  // of +0x20, else 0x40f050's
void* config_character2_0x40f190(void* c);     // of +0x1c, else 0x40f090's
// Setters: a non-empty name (_strdup, the old one freed), or the name of a
// vehicle type (+0x14) / character (+0xc) when not null.
void config_set_name_0x40f220(void* c, const char* name);
void config_set_vehicle_type_0x40f260(void* c, void* vehicle_type);
void config_set_character_0x40f2a0(void* c, void* character);
void config_set_c_0x40f2e0(void* c, const char* name);
void config_set_b10_0x40f320(void* c, u8 v);
void config_set_w18_0x40f330(void* c, u32 v);
void config_set_name2_0x40f340(void* c, const char* name);
void config_set_vehicle_type2_0x40f380(void* c, void* vehicle_type);
void config_set_character2_0x40f3c0(void* c, void* character);

// 0x40f400 (cdecl: settings, format, ...; PT-BR 0x40f3d0): the item named by the format
// (vsprintf into 0x100 bytes) is added at the head of the locked list unless
// it is there already (_stricmp).
void config_lock_0x40f400(void* c, const char* fmt, __builtin_va_list ap);
// 0x40f4b0 (cdecl: settings, format, ...): the item named by the format is
// unlinked and deleted.
void config_unlock_0x40f4b0(void* c, const char* fmt, __builtin_va_list ap);
// The two as the original calls them (cdecl, variadic).
void config_lockf(void* c, const char* fmt, ...);
void config_unlockf(void* c, const char* fmt, ...);

// 0x40f550 (settings, name, number): a record at the head of the settings'
// list, its name (or 16 bytes cleared with _strnset, which stops at a 0) and
// number, and the default table (David/Benny/City 600 ... Lennart/Spike/
// Company 100; times 360 s to 460 s).
void* record_ctor_0x40f550(void* r, void* c, const char* name, u32 number);
// 0x40f960 / 0x40fa70 (player): the player's points / time entered in a
// record's table (settings.cpp); the new entry, or null.
void* record_add_points_0x40f960(void* rec, void* player);
void* record_add_time_0x40fa70(void* rec, void* player);

// Characters (0x20; game +0x1244): constructor 0x40e240 (game, name),
// destructor body 0x40e2d0, portraits loaded 0x40e370 (settings.cpp).
void* character_ctor_0x40e240(void* o, Game* g, const char* name);
void character_dtor_0x40e2d0(void* o);
bool character_load_0x40e370(void* o);

}  // namespace pux::pue1::game

// C runtime calls of the settings and start-up areas that src/game/crt.h does
// not have (settings.cpp): msvcrt's through the exe's import slots in the
// substitution build, the host's natively.
#include "game/crt.h"
namespace pux::pue1::game::crtx {
int fseek(crt::File* f, int32_t off, int whence);
int32_t ftell(crt::File* f);
unsigned fwrite(const void* s, unsigned size, unsigned n, crt::File* f);
char* strnset(char* s, int c, unsigned n);  // _strnset: stops at a 0
int toupper(int c);
int vsprintf(char* d, const char* fmt, __builtin_va_list ap);
}  // namespace pux::pue1::game::crtx
