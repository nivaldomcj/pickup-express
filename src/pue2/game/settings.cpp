// The settings object and PickupExpress.cfg (settings.h), ported from the
// assembly 0x40e2b0-0x40f7d3.
#include "game/settings.h"

#include "game/crt.h"
#include "game/exe.h"
#include "game/leaf.h"
#include "game/game.h"

#ifdef PUX_SUBST
extern "C" {
int __cdecl fseek(FILE*, long, int);
long __cdecl ftell(FILE*);
unsigned __cdecl fwrite(const void*, unsigned, unsigned, FILE*);
char* __cdecl _strnset(char*, int, unsigned);
int __cdecl toupper(int);
int __cdecl vsprintf(char*, const char*, __builtin_va_list);
}
#else
#include <cctype>
#include <cstdio>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"  // msvcrt's unbounded vsprintf, as the original
#endif

namespace pux::pue2::game {

// ---- the C runtime additions ---------------------------------------------------------
namespace crtx {
#ifdef PUX_SUBST
int fseek(crt::File* f, int32_t off, int whence) { return ::fseek(f, off, whence); }
int32_t ftell(crt::File* f) { return ::ftell(f); }
unsigned fwrite(const void* s, unsigned size, unsigned n, crt::File* f) { return ::fwrite(s, size, n, f); }
char* strnset(char* s, int c, unsigned n) { return ::_strnset(s, c, n); }
int toupper(int c) { return ::toupper(c); }
int vsprintf(char* d, const char* fmt, __builtin_va_list ap) { return ::vsprintf(d, fmt, ap); }
#else
int fseek(crt::File* f, int32_t off, int whence) { return std::fseek(reinterpret_cast<std::FILE*>(f), off, whence); }
int32_t ftell(crt::File* f) { return static_cast<int32_t>(std::ftell(reinterpret_cast<std::FILE*>(f))); }
unsigned fwrite(const void* s, unsigned size, unsigned n, crt::File* f) {
    return unsigned(std::fwrite(s, size, n, reinterpret_cast<std::FILE*>(f)));
}
char* strnset(char* s, int c, unsigned n) {
    for (unsigned i = 0; i < n && s[i]; ++i) s[i] = static_cast<char>(c);
    return s;
}
int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 0x20 : c; }  // msvcrt's in the C locale (a negative char kept)
int vsprintf(char* d, const char* fmt, __builtin_va_list ap) { return std::vsprintf(d, fmt, ap); }
#endif
}  // namespace crtx

using namespace cfg;

namespace cfg_detail {
inline Game* game_of(void* c) { return ptr<Game>(c, kGame); }
// The files' rolling XOR (the same both ways): the key starts at the file
// size's low byte and grows by the bytes left after each one.
inline void crypt(u8* p, int32_t n, u8 key) {
    for (int32_t left = n; left > 0;) {
        *p++ ^= key;
        --left;
        key = u8(key + u8(left));
    }
}
// A string field replaced by a copy of s (the old one freed).
inline void replace(void* c, unsigned off, const char* s) {
    if (char* old = ptr<char>(c, off)) crt::free(old);
    set_ptr(c, off, crt::strdup(s));
}
// A non-empty name (the setters 0x40ef00, 0x40efc0, 0x40f020).
inline void set_name(void* c, unsigned off, const char* name) {
    if (name && crt::strlen(name)) replace(c, off, name);
}
// The vehicle type named by `name` (or "Pop"), else "Pop", else the first
// (0x40ed10, inlined in 0x40e7f0 and 0x40ee60).
inline u8* vehicle_type(void* c, const char* name) {
    if (!name) name = exe::str(0x440470);  // "Pop"
    if (u8* v = game_find_vehicle_type_0x41c000(game_of(c), name)) return v;
    if (u8* v = game_find_vehicle_type_0x41c000(game_of(c), exe::str(0x440470))) return v;
    return game_next_vehicle_type_0x41be90(game_of(c), nullptr);
}
// The same for the characters ("Spike"; 0x40ed50).
inline u8* character(void* c, const char* name) {
    if (!name) name = exe::str(0x44047c);  // "Spike"
    if (u8* v = game_find_character_0x41bf70(game_of(c), name)) return v;
    if (u8* v = game_find_character_0x41bf70(game_of(c), exe::str(0x44047c))) return v;
    return game_next_character_0x41be70(game_of(c), nullptr);
}
// The locked item named by buf, or 0 (the walk of 0x40ec10, 0x40f0e0, 0x40f190).
inline u8* find_lock(void* c, const char* buf) {
    u8* p = nullptr;
    do p = leaf_detail::step(c, kLocks, p, kLockNext);
    while (p && crt::stricmp(reinterpret_cast<char*>(p), buf) != 0);
    return p;
}
}  // namespace cfg_detail
using namespace cfg_detail;

void* config_ctor_0x40e2b0(void* c, Game* g, const char* path) {
    set_ptr(c, kPath, crt::strdup(path ? path : exe::str(0x44045c)));  // "Pickup.cfg"
    set_ptr(c, kGame, g);
    at<u32>(c, kW24) = 1;
    at<u8>(c, kB31) = 1;
    at<u32>(c, kRecords) = 0;
    at<u32>(c, kLocks) = 0;
    at<u32>(c, kName) = 0;
    at<u32>(c, kVehicle) = 0;
    at<u32>(c, kCharacter) = 0;
    at<u32>(c, kC) = 0;
    at<u8>(c, kB10) = 0;
    at<u32>(c, kName2) = 0;
    at<u32>(c, kW18) = 0;
    at<u32>(c, kVehicle2) = 0;
    at<u32>(c, kCharacter2) = 0;
    at<u32>(c, kVolume) = 0x3f800000;  // 1.0
    at<u32>(c, kCdVolume) = 0x3f800000;
    at<u8>(c, kB30) = 0;
    config_clear_0x40e340(c);
    return c;
}

void config_dtor_0x40e320(void* c) {
    config_clear_0x40e340(c);
    if (char* p = ptr<char>(c, kPath)) crt::free(p);
}

void config_clear_0x40e340(void* c) {
    while (u8* r = ptr<u8>(c, kRecords)) {
        if (u8* n = ptr<u8>(r, kRecNext)) at<u32>(n, kRecPrev) = at<u32>(r, kRecPrev);
        if (u8* p = ptr<u8>(r, kRecPrev))
            at<u32>(p, kRecNext) = at<u32>(r, kRecNext);
        else
            at<u32>(ptr<u8>(r, kRecOwner), kRecords) = at<u32>(r, kRecNext);
        ::operator delete(r);
    }
    static constexpr unsigned kNames[] = {kName, kCharacter, kVehicle, kC, kName2, kCharacter2, kVehicle2};
    for (unsigned off : kNames)
        if (char* p = ptr<char>(c, off)) {
            crt::free(p);
            at<u32>(c, off) = 0;
        }
}

bool config_load_0x40e410(void* c) {
    crt::File* f = crt::fopen(ptr<char>(c, kPath), exe::str(0x440104));  // "rb"
    if (!f) return false;
    crtx::fseek(f, 0, 2);
    const u32 size = u32(crtx::ftell(f));
    crtx::fseek(f, 0, 0);
    if (size < 0x98) {  // PUE2's header is 0x98 (PT-BR's 0x94; docs/formats/pickupexpress-cfg.md)
        crt::fclose(f);
        return false;
    }
    u8 h[0x98];
    crt::fread(h, 0x98, 1, f);
    crypt(h, 0x98, u8(size));
    // "PCF3", the bytes sign-extended (movsx) and shifted in.
    u32 magic = u32(int32_t(int8_t(h[0])));
    for (int i = 1; i < 4; ++i) magic = (magic << 8) + u32(int32_t(int8_t(h[i])));
    if (magic != 0x50434633) {
        crt::fclose(f);
        return false;
    }
    const char* hs = reinterpret_cast<const char*>(h);
    if (crt::strlen(hs + 0x4)) replace(c, kName, hs + 0x4);
    replace(c, kCharacter, hs + 0x14);
    replace(c, kVehicle, hs + 0x24);
    if (crt::strlen(hs + 0x34)) replace(c, kC, hs + 0x34);
    at<u8>(c, kB10) = h[0x44];
    // The second player's fields from the first player's (header +0x4, +0x14,
    // +0x24), as the original reads them.
    if (crt::strlen(hs + 0x4)) replace(c, kName2, hs + 0x4);
    at<u32>(c, kW18) = at<u32>(h, 0x58);
    replace(c, kCharacter2, hs + 0x14);
    replace(c, kVehicle2, hs + 0x24);
    // PUE2's tail: +0x84 the word, +0x88 a byte, +0x8c and +0x90 the volumes, +0x94 a byte.
    at<u32>(c, kVolume) = at<u32>(h, 0x8c);  // fld / fstp of a float
    at<u8>(c, kB31) = h[0x94];
    at<u32>(c, kCdVolume) = at<u32>(h, 0x90);
    at<u32>(c, kW24) = at<u32>(h, 0x84);
    at<u8>(c, kB30) = h[0x88];
    const u32 records = at<u32>(h, 0x7c), locks = at<u32>(h, 0x80);
    if (records) {
        u32 n = records;
        do {
            u8 b[0x164];
            crt::fread(b, 0x164, 1, f);
            crypt(b, 0x164, u8(size));
            void* p = ::operator new(kRecordSize);
            u8* r = static_cast<u8*>(p ? record_ctor_0x40f230(p, c, nullptr, 0) : nullptr);
            crt::strcpy(reinterpret_cast<char*>(r + kRecName), reinterpret_cast<char*>(b));
            at<u32>(r, kRecNumber) = at<u32>(b, 0x10);
            for (unsigned k = 0; k < 6; ++k) {
                u8* e = r + 0x40 * k;
                u8* s = b + 0x14 + 0x38 * k;
                e[0] = 0;
                crt::strcpy(reinterpret_cast<char*>(e + 0x1), reinterpret_cast<const char*>(s));
                crt::strcpy(reinterpret_cast<char*>(e + 0x11), reinterpret_cast<const char*>(s + 0x10));
                crt::strcpy(reinterpret_cast<char*>(e + 0x21), reinterpret_cast<const char*>(s + 0x20));
                at<u32>(e, 0x38) = at<u32>(s, 0x30);
                at<u32>(e, 0x3c) = at<u32>(s, 0x34);
            }
        } while (--n);
    }
    if (locks) {
        u32 n = locks;
        do {
            u8 b[0x40];
            crt::fread(b, 0x40, 1, f);
            crypt(b, 0x40, u8(size));
            if (u8* l = static_cast<u8*>(::operator new(kLockSize))) {
                set_ptr(l, kLockOwner, c);
                at<u32>(l, kLockNext) = at<u32>(c, kLocks);
                if (u8* head = ptr<u8>(l, kLockNext)) set_ptr(head, kLockPrev, l);
                set_ptr(ptr<u8>(l, kLockOwner), kLocks, l);
                at<u32>(l, kLockPrev) = 0;
                crt::strcpy(reinterpret_cast<char*>(l), reinterpret_cast<char*>(b));
            }
        } while (--n);
    }
    crt::fclose(f);
    return true;
}

bool config_save_0x40e7f0(void* c) {
    crt::File* f = crt::fopen(ptr<char>(c, kPath), exe::str(0x44048c));  // "wb"
    if (!f) return false;
    u32 size = 0x98, records = 0, locks = 0;
    for (u8* r = leaf_detail::step(c, kRecords, nullptr, kRecNext); r; r = leaf_detail::step(c, kRecords, r, kRecNext))
        size += 0x164, ++records;
    for (u8* l = leaf_detail::step(c, kLocks, nullptr, kLockNext); l; l = leaf_detail::step(c, kLocks, l, kLockNext))
        size += 0x40, ++locks;
    // The header. The original clears only the name fields and writes the
    // rest of its stack as it finds it; cleared here.
    u8 h[0x98] = {};
    char* hs = reinterpret_cast<char*>(h);
    h[0] = 'P', h[1] = 'C', h[2] = 'F', h[3] = '3';
    const char* name = ptr<char>(c, kName);
    crt::strcpy(hs + 0x4, name ? name : exe::str(0x440484));  // "Player"
    crt::strcpy(hs + 0x14, ptr<char>(character(c, ptr<char>(c, kCharacter)), 0xc));
    crt::strcpy(hs + 0x24, ptr<char>(vehicle_type(c, ptr<char>(c, kVehicle)), 0x14));
    const char* cname = ptr<char>(c, kC);
    crt::strcpy(hs + 0x34, cname ? cname : exe::str(0x440468));  // "None"
    h[0x44] = at<u8>(c, kB10);
    const char* name2 = ptr<char>(c, kName2);
    if (!name2) name2 = name ? name : exe::str(0x440484);
    crt::strcpy(hs + 0x45, name2);
    at<u32>(h, 0x58) = at<u32>(c, kW18);
    u8* ch2 = nullptr;
    if (const char* s = ptr<char>(c, kCharacter2)) ch2 = game_find_character_0x41bf70(game_of(c), s);
    if (!ch2) ch2 = static_cast<u8*>(config_character_0x40ed50(c));
    crt::strcpy(hs + 0x5c, ptr<char>(ch2, 0xc));
    u8* vt2 = nullptr;
    if (const char* s = ptr<char>(c, kVehicle2)) vt2 = game_find_vehicle_type_0x41c000(game_of(c), s);
    if (!vt2) vt2 = static_cast<u8*>(config_vehicle_type_0x40ed10(c));
    crt::strcpy(hs + 0x6c, ptr<char>(vt2, 0x14));
    at<u32>(h, 0x84) = at<u32>(c, kW24);
    h[0x88] = at<u8>(c, kB30);  // PUE2's tail (load above)
    at<u32>(h, 0x8c) = at<u32>(c, kVolume);  // fld / fstp of a float
    at<u32>(h, 0x90) = at<u32>(c, kCdVolume);
    h[0x94] = at<u8>(c, kB31);
    at<u32>(h, 0x7c) = records;
    at<u32>(h, 0x80) = locks;
    crypt(h, 0x98, u8(size));
    crtx::fwrite(h, 0x98, 1, f);
    // One buffer for every record (the bytes after each string are the
    // previous record's, as on the original's stack).
    u8 b[0x164] = {};
    for (u8* r = leaf_detail::step(c, kRecords, nullptr, kRecNext); r; r = leaf_detail::step(c, kRecords, r, kRecNext)) {
        crt::strcpy(reinterpret_cast<char*>(b), reinterpret_cast<char*>(r + kRecName));
        at<u32>(b, 0x10) = at<u32>(r, kRecNumber);
        for (unsigned k = 0; k < 6; ++k) {
            u8* e = r + 0x40 * k;
            u8* s = b + 0x14 + 0x38 * k;
            crt::strcpy(reinterpret_cast<char*>(s), reinterpret_cast<const char*>(e + 0x1));
            crt::strcpy(reinterpret_cast<char*>(s + 0x10), reinterpret_cast<const char*>(e + 0x11));
            crt::strcpy(reinterpret_cast<char*>(s + 0x20), reinterpret_cast<const char*>(e + 0x21));
            at<u32>(s, 0x30) = at<u32>(e, 0x38);
            at<u32>(s, 0x34) = at<u32>(e, 0x3c);
        }
        crypt(b, 0x164, u8(size));
        crtx::fwrite(b, 0x164, 1, f);
    }
    u8 lb[0x40] = {};
    for (u8* l = leaf_detail::step(c, kLocks, nullptr, kLockNext); l; l = leaf_detail::step(c, kLocks, l, kLockNext)) {
        crt::strcpy(reinterpret_cast<char*>(lb), reinterpret_cast<char*>(l));
        crypt(lb, 0x40, u8(size));
        crtx::fwrite(lb, 0x40, 1, f);
    }
    crt::fclose(f);
    return true;
}

void* config_record_0x40ec80(void* c, const char* name, u32 number) {
    for (u8* r = leaf_detail::step(c, kRecords, nullptr, kRecNext); r; r = leaf_detail::step(c, kRecords, r, kRecNext))
        if (crt::stricmp(reinterpret_cast<char*>(r + kRecName), name) == 0 && at<u32>(r, kRecNumber) == number) return r;
    void* p = ::operator new(kRecordSize);
    return p ? record_ctor_0x40f230(p, c, name, number) : nullptr;
}

// ---- getters ---------------------------------------------------------------------------
const char* config_name_0x40ed00(void* c) {
    const char* s = ptr<char>(c, kName);
    return s ? s : exe::str(0x440484);  // "Player"
}
void* config_vehicle_type_0x40ed10(void* c) { return vehicle_type(c, ptr<char>(c, kVehicle)); }
void* config_character_0x40ed50(void* c) { return character(c, ptr<char>(c, kCharacter)); }
const char* config_c_0x40ed90(void* c) {
    const char* s = ptr<char>(c, kC);
    return s ? s : exe::str(0x440468);  // "None"
}
const char* config_name2_0x40ee40(void* c) {
    if (const char* s = ptr<char>(c, kName2)) return s;
    const char* s = ptr<char>(c, kName);
    return s ? s : exe::str(0x440484);
}
void* config_vehicle_type2_0x40ee60(void* c) {
    if (const char* s = ptr<char>(c, kVehicle2))
        if (u8* v = game_find_vehicle_type_0x41c000(game_of(c), s)) return v;
    return vehicle_type(c, ptr<char>(c, kVehicle));
}
void* config_character2_0x40eeb0(void* c) {
    if (const char* s = ptr<char>(c, kCharacter2))
        if (u8* v = game_find_character_0x41bf70(game_of(c), s)) return v;
    return character(c, ptr<char>(c, kCharacter));
}

// ---- setters ---------------------------------------------------------------------------
void config_set_name_0x40ef00(void* c, const char* name) { set_name(c, kName, name); }
void config_set_vehicle_type_0x40ef40(void* c, void* vt) {
    if (vt) replace(c, kVehicle, ptr<char>(vt, 0x14));
}
void config_set_character_0x40ef80(void* c, void* ch) {
    if (ch) replace(c, kCharacter, ptr<char>(ch, 0xc));
}
void config_set_c_0x40efc0(void* c, const char* name) { set_name(c, kC, name); }
void config_set_b10_0x40f000(void* c, u8 v) { at<u8>(c, kB10) = v; }
void config_set_w18_0x40f010(void* c, u32 v) { at<u32>(c, kW18) = v; }
void config_set_name2_0x40f020(void* c, const char* name) { set_name(c, kName2, name); }
void config_set_vehicle_type2_0x40f060(void* c, void* vt) {
    if (vt) replace(c, kVehicle2, ptr<char>(vt, 0x14));
}
void config_set_character2_0x40f0a0(void* c, void* ch) {
    if (ch) replace(c, kCharacter2, ptr<char>(ch, 0xc));
}

// ---- locked items ----------------------------------------------------------------------
void config_lock_0x40f0e0(void* c, const char* fmt, __builtin_va_list ap) {
    char buf[0x100];
    crtx::vsprintf(buf, fmt, ap);
    if (find_lock(c, buf)) return;
    u8* l = static_cast<u8*>(::operator new(kLockSize));
    if (!l) return;
    set_ptr(l, kLockOwner, c);
    at<u32>(l, kLockNext) = at<u32>(c, kLocks);
    if (u8* head = ptr<u8>(l, kLockNext)) set_ptr(head, kLockPrev, l);
    set_ptr(ptr<u8>(l, kLockOwner), kLocks, l);
    at<u32>(l, kLockPrev) = 0;
    crt::strcpy(reinterpret_cast<char*>(l), buf);
}

void config_unlock_0x40f190(void* c, const char* fmt, __builtin_va_list ap) {
    char buf[0x100];
    crtx::vsprintf(buf, fmt, ap);
    u8* l = find_lock(c, buf);
    if (!l) return;
    if (u8* n = ptr<u8>(l, kLockNext)) at<u32>(n, kLockPrev) = at<u32>(l, kLockPrev);
    if (u8* p = ptr<u8>(l, kLockPrev))
        at<u32>(p, kLockNext) = at<u32>(l, kLockNext);
    else
        at<u32>(ptr<u8>(l, kLockOwner), kLocks) = at<u32>(l, kLockNext);
    ::operator delete(l);
}

void config_lockf(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_lock_0x40f0e0(c, fmt, ap);
    __builtin_va_end(ap);
}
void config_unlockf(void* c, const char* fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    config_unlock_0x40f190(c, fmt, ap);
    __builtin_va_end(ap);
}

// ---- records ---------------------------------------------------------------------------
void* record_ctor_0x40f230(void* rp, void* c, const char* name, u32 number) {
    u8* r = static_cast<u8*>(rp);
    set_ptr(r, kRecOwner, c);
    at<u32>(r, kRecNext) = at<u32>(c, kRecords);
    if (u8* head = ptr<u8>(r, kRecNext)) set_ptr(head, kRecPrev, r);
    set_ptr(ptr<u8>(r, kRecOwner), kRecords, r);
    at<u32>(r, kRecPrev) = 0;
    at<u32>(r, kRecNumber) = number;
    if (name)
        crt::strcpy(reinterpret_cast<char*>(r + kRecName), name);
    else
        crtx::strnset(reinterpret_cast<char*>(r + kRecName), 0, 0x10);
    // David/Silvio/Corolla, Carina/Diana/Yaris, Linus/Dakha/Helux, Jenny/Yio/Prius,
    // Eva/Sarah/YarisVerso, Lennart/Spike/Hiace (PUE2's; copied inline, as strcpy).
    static constexpr u32 kDrivers[6] = {0x440508, 0x440500, 0x4404f8, 0x4404f0, 0x4404ec, 0x4404e4};
    static constexpr u32 kCharacters[6] = {0x4404dc, 0x4404d4, 0x4404cc, 0x4404c8, 0x4404c0, 0x4404b8};
    static constexpr u32 kVehicles[6] = {0x4404b0, 0x4404a8, 0x4404a0, 0x440498, 0x440470, 0x440490};
    for (unsigned k = 0; k < 6; ++k) {
        u8* e = r + 0x40 * k;
        e[0] = 0;
        at<u32>(e, 0x38) = 600 - 100 * k;             // points
        at<u32>(e, 0x3c) = 36000000 + 2000000 * k;    // 360 s, 380 s, ... 460 s
        at<u32>(e, 0x34) = 5 - k;
    }
    for (unsigned k = 0; k < 6; ++k) crt::strcpy(reinterpret_cast<char*>(r + 0x40 * k + 0x1), exe::str(kDrivers[k]));
    for (unsigned k = 0; k < 6; ++k) crt::strcpy(reinterpret_cast<char*>(r + 0x40 * k + 0x11), exe::str(kCharacters[k]));
    for (unsigned k = 0; k < 6; ++k) crt::strcpy(reinterpret_cast<char*>(r + 0x40 * k + 0x21), exe::str(kVehicles[k]));
    return r;
}

// 0x40f4f0 / 0x40f5c0 (player): the player's result entered in the record's
// table: the six entries' flags (+0x00) cleared; the first entry the player
// beats (0x40f4f0: points +0x38 below the player's +0x4c, _ftol; 0x40f5c0: time
// +0x3c above the player's +0x48) takes it, the entries from there to the
// fifth moving down one (whole 0x40-byte entries, the rank +0x34 with them;
// the sixth is lost). The new entry: flag 1, the points (0 with a time), the
// time (0 with points), the player's name, character and vehicle names. Null
// when the player beats none.
namespace cfg_detail {
inline void* record_enter(u8* r, unsigned i, void* player, u32 points, u32 time) {
    for (unsigned k = 6 - 1; k > i; --k) crt::memcpy(r + 0x40 * k, r + 0x40 * (k - 1), 0x40);  // rep movsd, from the bottom
    u8* e = r + 0x40 * i;
    e[0] = 1;
    at<u32>(e, 0x38) = points;
    at<u32>(e, 0x3c) = time;
    crt::strcpy(reinterpret_cast<char*>(e + 0x01), player_name_0x42b2a0(player));
    crt::strcpy(reinterpret_cast<char*>(e + 0x11), player_character_name_0x42b2b0(player));
    crt::strcpy(reinterpret_cast<char*>(e + 0x21), player_vehicle_name_0x42b2d0(player));
    return e;
}
// _ftol (0x43b3e0) of a float: truncation, the low word.
inline int32_t ftol_f(float v) { return static_cast<int32_t>(static_cast<i64>(v)); }
}  // namespace cfg_detail

void* record_add_points_0x40f4f0(void* rec, void* player) {
    u8* r = static_cast<u8*>(rec);
    for (unsigned k = 0; k < 6; ++k) r[0x40 * k] = 0;
    const int32_t pts = cfg_detail::ftol_f(at<float>(player, 0x4c));
    unsigned i = 0;
    while (i < 6 && !(at<int32_t>(r + 0x40 * i, 0x38) < pts)) ++i;  // jl
    if (i > 5) return nullptr;
    return cfg_detail::record_enter(r, i, player, u32(cfg_detail::ftol_f(at<float>(player, 0x4c))), 0);
}

void* record_add_time_0x40f5c0(void* rec, void* player) {
    u8* r = static_cast<u8*>(rec);
    for (unsigned k = 0; k < 6; ++k) r[0x40 * k] = 0;
    const int32_t time = at<int32_t>(player, 0x48);
    unsigned i = 0;
    while (i < 6 && !(at<int32_t>(r + 0x40 * i, 0x3c) > time)) ++i;  // jg
    if (i > 5) return nullptr;
    return cfg_detail::record_enter(r, i, player, 0, at<u32>(player, 0x48));
}

// ---- characters (0x40e0e0-0x40e5ad) ----------------------------------------------------
// Character (0x20; the game's list +0x1238): +0x00 next, +0x04 previous,
// +0x08 the game, +0x0c name (_strdup), +0x10 GtTextureGroup ("Characters"),
// +0x14 / +0x18 / +0x1c the portraits <name>32, <name>64, <name>128
// (GtTextureReference).
void* character_ctor_0x40e0e0(void* o, Game* g, const char* name) {
    set_ptr(o, 0x8, g);
    at<u32>(o, 0x0) = at<u32>(g, 0x1238);
    if (u8* n = ptr<u8>(o, 0x0)) set_ptr(n, 0x4, o);
    set_ptr(ptr<u8>(o, 0x8), 0x1238, o);
    at<u32>(o, 0x4) = 0;
    set_ptr(o, 0xc, name ? crt::strdup(name) : nullptr);
    GtTextureGroup* tg = cc_new<GtTextureGroup>(ptr<GtDevice>(ptr<u8>(o, 0x8), 0x12cc));
    set_ptr(o, 0x10, tg);
    tg->AddSearchPath(xstr(0x440438));  // "Characters"
    at<u32>(o, 0x14) = 0;
    at<u32>(o, 0x18) = 0;
    at<u32>(o, 0x1c) = 0;
    return o;
}

// 0x40e170: the destructor body: out of the game's list, the portraits 128
// and 32 freed (the 64 one is left, as the original), the texture group and
// the name freed.
void character_dtor_0x40e170(void* o) {
    if (u8* n = ptr<u8>(o, 0x0)) at<u32>(n, 0x4) = at<u32>(o, 0x4);
    if (u8* p = ptr<u8>(o, 0x4))
        at<u32>(p, 0x0) = at<u32>(o, 0x0);
    else
        at<u32>(ptr<u8>(o, 0x8), 0x1238) = at<u32>(o, 0x0);
    if (GtTextureReference* r = ptr<GtTextureReference>(o, 0x1c)) cc_delete(r);
    at<u32>(o, 0x1c) = 0;
    if (GtTextureReference* r = ptr<GtTextureReference>(o, 0x14)) cc_delete(r);
    at<u32>(o, 0x14) = 0;
    if (GtTextureGroup* tg = ptr<GtTextureGroup>(o, 0x10)) cc_delete(tg);
    at<u32>(o, 0x10) = 0;
    if (void* s = ptr<void>(o, 0xc)) {
        crt::free(s);
        at<u32>(o, 0xc) = 0;
    }
}

// 0x40e210: the portraits loaded ("%s128", "%s64", "%s32" of the name, each
// the format of LoadTexture); false at the first that does not load.
bool character_load_0x40e210(void* o) {
    char b[0x20];
    crt::sprintf(b, exe::str(0x440454), ptr<char>(o, 0xc));  // "%s128"
    set_ptr(o, 0x1c, ptr<GtTextureGroup>(o, 0x10)->LoadTexture(b));
    if (!at<u32>(o, 0x1c)) return false;
    crt::sprintf(b, exe::str(0x44044c), ptr<char>(o, 0xc));  // "%s64"
    set_ptr(o, 0x18, ptr<GtTextureGroup>(o, 0x10)->LoadTexture(b));
    if (!at<u32>(o, 0x18)) return false;
    crt::sprintf(b, exe::str(0x440444), ptr<char>(o, 0xc));  // "%s32"
    set_ptr(o, 0x14, ptr<GtTextureGroup>(o, 0x10)->LoadTexture(b));
    return at<u32>(o, 0x14) != 0;
}

}  // namespace pux::pue2::game
