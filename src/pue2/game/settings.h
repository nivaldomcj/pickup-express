// The settings object and PickupExpress.cfg (docs/formats/pickupexpress-cfg.md),
// ported from the assembly (docs/game/pickup-exe.md, "Settings, records, unlocks &
// cheats"): constructor 0x40e2b0, load 0x40e410, save 0x40e7f0, the getters
// and setters 0x40ed00-0x40f0a0, the locked items 0x40f0e0 / 0x40f190 and the
// records (0x40ec80, constructor 0x40f230). The numeric getters/setters
// 0x40eda0-0x40ee30 and the lock test 0x40ec10 are leaf.h's. Definitions in
// settings.cpp.
//
// Settings (0x44; the game's +0x74):
//   +0x00 player name  +0x04 character name  +0x08 vehicle name  +0x0c a name
//   ("None" by default)  +0x10 (byte)  +0x14 second name  +0x18 (word)
//   +0x1c second character  +0x20 second vehicle (all _strdup, 0 = default)
//   PUE2: +0x24 the file's path  +0x28 the game  +0x2c records (list)  +0x30 locked
//   items (list)  +0x34 (word, 1)  +0x38, +0x39 (bytes)  +0x3c effects volume  +0x40 CD
//   volume (floats, 1.0); PT-BR's order is +0x24 word, +0x28/+0x2c volumes, +0x30/+0x31
//   bytes, +0x34 path, +0x38 game, +0x3c records, +0x40 locks
// Record (0x1a0): six entries of 0x40 (+0x00 byte 0, +0x01 driver, +0x11
//   character, +0x21 vehicle (char[16] each), +0x34 rank 5..0, +0x38 points,
//   +0x3c time in 10 us ticks), +0x180 next, +0x184 previous, +0x188 the
//   settings, +0x18c name (char[16]), +0x19c a number (the name and number
//   find it).
// Locked item (0x4c): +0x00 its name (char[64]), +0x40 next, +0x44
//   previous, +0x48 the settings.
#pragma once

#include "game/core.h"

namespace pux::pue2::game {

struct Game;

namespace cfg {
// PUE2's order of the fields from +0x24 (10.5.1, docs/original/pue2-exe.md): PT-BR's +0x24 int,
// +0x28/+0x2c floats, +0x30/+0x31 bytes, +0x34 path, +0x38 game, +0x3c records, +0x40 locks are
// PUE2's +0x34, +0x3c/+0x40, +0x38/+0x39, +0x24, +0x28, +0x2c, +0x30.
constexpr unsigned kSize = 0x44, kName = 0x0, kCharacter = 0x4, kVehicle = 0x8, kC = 0xc, kB10 = 0x10, kName2 = 0x14, kW18 = 0x18,
                   kCharacter2 = 0x1c, kVehicle2 = 0x20, kW24 = 0x34, kVolume = 0x3c, kCdVolume = 0x40, kB30 = 0x38, kB31 = 0x39,
                   kPath = 0x24, kGame = 0x28, kRecords = 0x2c, kLocks = 0x30;
constexpr unsigned kRecordSize = 0x1a0, kRecNext = 0x180, kRecPrev = 0x184, kRecOwner = 0x188, kRecName = 0x18c, kRecNumber = 0x19c;
constexpr unsigned kLockSize = 0x4c, kLockNext = 0x40, kLockPrev = 0x44, kLockOwner = 0x48;
}  // namespace cfg

// 0x40e2b0 (game, path): the path (_strdup; "Pickup.cfg" when null), the
// game, defaults (+0x24 1, volumes 1.0, +0x31 1, the rest 0), then 0x40e340.
void* config_ctor_0x40e2b0(void* c, Game* g, const char* path);
// 0x40e320: 0x40e340, then the path freed.
void config_dtor_0x40e320(void* c);
// 0x40e340: every record unlinked and deleted, the seven names freed and
// cleared. The locked items are left (never freed).
void config_clear_0x40e340(void* c);
// 0x40e410: reads the file (false when missing, shorter than 0x94 or not
// PCF3). The header's names go to +0x0, +0x4, +0x8, +0xc; +0x14, +0x1c and
// +0x20 get the first player's name, character and vehicle again (header
// +0x4, +0x14, +0x24; the second player's +0x45, +0x5c, +0x6c are never read).
// Records and locked items are added at the head of their lists, so their
// order reverses at every load.
bool config_load_0x40e410(void* c);
// 0x40e7f0: writes the whole file (false when it cannot be created).
bool config_save_0x40e7f0(void* c);
// 0x40ec80 (name, number): the record with that name (_stricmp) and number,
// else a new one (0x40f230) at the head of the list.
void* config_record_0x40ec80(void* c, const char* name, u32 number);

// Getters: a name, or the game's character / vehicle type of that name with
// the defaults "Pop" / "Spike" / the first one.
const char* config_name_0x40ed00(void* c);     // +0x0, or "Player"
void* config_vehicle_type_0x40ed10(void* c);   // of +0x8, "Pop", the first
void* config_character_0x40ed50(void* c);      // of +0x4, "Spike", the first
const char* config_c_0x40ed90(void* c);        // +0xc, or "None"
const char* config_name2_0x40ee40(void* c);    // +0x14, +0x0, or "Player"
void* config_vehicle_type2_0x40ee60(void* c);  // of +0x20, else 0x40ed10's
void* config_character2_0x40eeb0(void* c);     // of +0x1c, else 0x40ed50's
// Setters: a non-empty name (_strdup, the old one freed), or the name of a
// vehicle type (+0x14) / character (+0xc) when not null.
void config_set_name_0x40ef00(void* c, const char* name);
void config_set_vehicle_type_0x40ef40(void* c, void* vehicle_type);
void config_set_character_0x40ef80(void* c, void* character);
void config_set_c_0x40efc0(void* c, const char* name);
void config_set_b10_0x40f000(void* c, u8 v);
void config_set_w18_0x40f010(void* c, u32 v);
void config_set_name2_0x40f020(void* c, const char* name);
void config_set_vehicle_type2_0x40f060(void* c, void* vehicle_type);
void config_set_character2_0x40f0a0(void* c, void* character);

// 0x40f0e0 (cdecl: settings, format, ...): the item named by the format
// (vsprintf into 0x100 bytes) is added at the head of the locked list unless
// it is there already (_stricmp).
void config_lock_0x40f0e0(void* c, const char* fmt, __builtin_va_list ap);
// 0x40f190 (cdecl: settings, format, ...): the item named by the format is
// unlinked and deleted.
void config_unlock_0x40f190(void* c, const char* fmt, __builtin_va_list ap);
// The two as the original calls them (cdecl, variadic).
void config_lockf(void* c, const char* fmt, ...);
void config_unlockf(void* c, const char* fmt, ...);

// 0x40f230 (settings, name, number): a record at the head of the settings'
// list, its name (or 16 bytes cleared with _strnset, which stops at a 0) and
// number, and the default table (David/Benny/City 600 ... Lennart/Spike/
// Company 100; times 360 s to 460 s).
void* record_ctor_0x40f230(void* r, void* c, const char* name, u32 number);
// 0x40f4f0 / 0x40f5c0 (player): the player's points / time entered in a
// record's table (settings.cpp); the new entry, or null.
void* record_add_points_0x40f4f0(void* rec, void* player);
void* record_add_time_0x40f5c0(void* rec, void* player);

// Characters (0x20; game +0x1244): constructor 0x40e0e0 (game, name),
// destructor body 0x40e170, portraits loaded 0x40e210 (settings.cpp).
void* character_ctor_0x40e0e0(void* o, Game* g, const char* name);
void character_dtor_0x40e170(void* o);
bool character_load_0x40e210(void* o);

}  // namespace pux::pue2::game

// C runtime calls of the settings and start-up areas that src/game/crt.h does
// not have (settings.cpp): msvcrt's through the exe's import slots in the
// substitution build, the host's natively.
#include "game/crt.h"
namespace pux::pue2::game::crtx {
int fseek(crt::File* f, int32_t off, int whence);
int32_t ftell(crt::File* f);
unsigned fwrite(const void* s, unsigned size, unsigned n, crt::File* f);
char* strnset(char* s, int c, unsigned n);  // _strnset: stops at a 0
int toupper(int c);
int vsprintf(char* d, const char* fmt, __builtin_va_list ap);
}  // namespace pux::pue2::game::crtx
