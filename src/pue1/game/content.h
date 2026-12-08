// The content lists: the scans of Towns\, Vehicles\, Sponsors\ and
// Packages\ at start-up, and the vehicle and package types they make,
// ported from the assembly (docs/game/pickup-exe.md, "Content lists" and
// "Packages & delivery"; docs/formats/vcfg.md). Callees not ported yet:
// pending/town.def.
//
// VehicleType (0xe8, vtable 0x43cb78 = {0x431440 delete, 0x431520 load,
// 0x4318c0 create the car}; in the game's list +0x124c):
//   +0x00 vtable  +0x04 next  +0x08 prev  +0x0c the game
//   +0x10 (byte) loaded  +0x11 (byte) .vcfg flag  +0x12 (byte) the .avi exists
//   +0x14 file stem  +0x18 folder  +0x1c model name (all _strdup; the
//   model name is the stem until the .vcfg's 32 bytes replace it)
//   +0x20 CcWorld (0x7c)  +0x24 GtTextureGroup (Vehicles\<f>\Textures, ".",
//   General\Textures)  +0x28 picture  +0x2c logo  +0x30 folder picture
//   +0x34 General\Blink16  +0x38 General\Shadow (GtTextureReference)
//   +0x3c blueprint "root"  +0x40 sound object (game +0x12f0 slot 9)
//   +0x44 engine sound (0x408d30 of +0x40, the .wav)
//   +0x48..+0xe4 the .vcfg's numbers (vcfg.md; defaults in the constructor)
//
// PackageType (0x2c, vtable 0x43ca34 = {0x429ad0 delete, 0x429bb0 load,
// 0x429c70 spawn a PackageBody}; in the game's list +0x1250):
//   +0x00 vtable  +0x04 next  +0x08 prev  +0x0c the game
//   +0x10 (byte) loaded  +0x11 (byte) the folder is "aftonbladet" (_stricmp)
//   +0x14 folder (_strdup)  +0x18 CcWorld  +0x1c GtTextureGroup
//   (Packages\<p>\Textures, ".")  +0x20 <p>64  +0x24 <p>256
//   (GtTextureReference)  +0x28 blueprint "root"
#pragma once

#include "game/platform_stubs.h"
#include "game/town.h"

namespace pux::pue1::game {

// vehicle.h: the car constructor 0x431900 and the size a car is allocated with
// (0x1250; natively the Car's own size).
template <class X>
void* vehicle_ctor_0x431900(void* o, void* type, Game* g, u32 id, const Spawn* spawn);
unsigned vehicle_alloc_size();


// Defined by other areas (src/game/game.h includes them all):
void* package_ctor_0x42a100(void* self, void* type, Game* g, u32 id, void* spot, void* pickup, void* drop);  // package.h


namespace game {
// PUE1 has no sponsors: kSponsors and kSponsor (PT-BR +0x1248, +0x12e4) are no
// field of its game object (docs/port/pue1.md); an offset past its end, so a
// use left over from PT-BR's code reads nothing of PUE1's (10.4.5 removes them).
constexpr unsigned kSponsors = 0x10000, kVehicleTypes = 0x1240, kPackageTypes = 0x1244, kSponsor = 0x10004, kSound = 0x12e0;
}
namespace vtype {
constexpr unsigned kSize = 0xe8, kNext = 0x04, kPrev = 0x08, kGame = 0x0c, kLoaded = 0x10, kFlag = 0x11, kVideo = 0x12,
                   kStem = 0x14, kFolder = 0x18, kModel = 0x1c, kWorld = 0x20, kTextures = 0x24, kBlueprint = 0x3c,
                   kSoundObj = 0x40, kSound = 0x44;
}
namespace ptype {
constexpr unsigned kSize = 0x2c, kNext = 0x04, kPrev = 0x08, kGame = 0x0c, kLoaded = 0x10, kAftonbladet = 0x11,
                   kName = 0x14, kWorld = 0x18, kTextures = 0x1c, kTex64 = 0x20, kTex256 = 0x24, kBlueprint = 0x28;
}

[[noreturn]] void not_ported(unsigned addr, const char* name);  // pending.cpp

// 0x408d30 (sound object, format, ...): loads a sound file; cdecl with the
// object as its first stack argument (the original's in the substitution build;
// natively platform_stubs.cpp's: no sound device, null).
#ifdef PUX_SUBST
inline void* sound_load_0x408d30(void* snd, const char* fmt, const char* a, const char* b) {
    return orig<void*(__cdecl*)(void*, const char*, ...)>(0x408d30)(snd, fmt, a, b);
}
#endif

// ---- VehicleType (0x431250..0x4318c0) ---------------------------------------

void* PUX_THISCALL vehicletype_delete_0x431440(void* t, u32 flags);
bool PUX_THISCALL vehicletype_load_0x431520(void* t);
void* PUX_THISCALL vehicletype_create_0x4318c0(void* t, u32 id, void* spawn);
inline void* const kVehicleTypeVtable[] = {
    slot(&vehicletype_delete_0x431440),
    slot(&vehicletype_load_0x431520),
    slot(&vehicletype_create_0x4318c0),
};

// 0x431250 (game, folder, stem): the names (stem, folder, the stem again as
// the model name; each _strdup'd unless null), a CcWorld, a texture group on
// the game's device with three search paths, the textures and blueprint
// cleared, the sound object from the game's sound device (+0x12f0, slot 9),
// first in the game's list, and the handling defaults.
inline void* vehicletype_ctor_0x431250(void* t, Game* g, const char* folder, const char* stem) {
    set_vtable(t, vtable_of(kVehicleTypeVtable, 0x43cb78));
    set_ptr(t, vtype::kGame, g);
    set_ptr(t, vtype::kStem, stem ? crt::strdup(stem) : nullptr);
    set_ptr(t, vtype::kFolder, folder ? crt::strdup(folder) : nullptr);
    set_ptr(t, vtype::kModel, stem ? crt::strdup(stem) : nullptr);
    set_ptr(t, vtype::kWorld, cc_new<CcWorld>());
    GtTextureGroup* tg = cc_new<GtTextureGroup>(ptr<GtDevice>(g, game::kDevice));  // the argument's +0x12e8
    set_ptr(t, vtype::kTextures, tg);
    tg->AddSearchPath(xstr(0x44256c), folder);  // "Vehicles\%s\Textures"
    ptr<GtTextureGroup>(t, vtype::kTextures)->AddSearchPath(xstr(0x440100), folder);  // "." (with a stray argument)
    ptr<GtTextureGroup>(t, vtype::kTextures)->AddSearchPath(xstr(0x442380), folder);  // "General\Textures"
    for (unsigned off = 0x28; off <= 0x3c; off += 4) at<u32>(t, off) = 0;
    set_ptr(t, vtype::kSoundObj, vcall<void*>(ptr<u8>(ptr<u8>(t, vtype::kGame), game::kSound), 9));
    at<u32>(t, vtype::kSound) = 0;
    at<u8>(t, vtype::kLoaded) = 0;
    at<u8>(t, vtype::kFlag) = 0;
    u8* gm = ptr<u8>(t, vtype::kGame);
    at<u32>(t, vtype::kNext) = at<u32>(gm, game::kVehicleTypes);
    if (u8* n = ptr<u8>(t, vtype::kNext)) set_ptr(n, vtype::kPrev, t);
    set_ptr(ptr<u8>(t, vtype::kGame), game::kVehicleTypes, t);
    at<u32>(t, 0x4c) = 3;
    at<u32>(t, 0x50) = 3;
    at<u32>(t, 0x54) = 3;
    at<u32>(t, 0x58) = 3;
    at<u32>(t, 0x64) = 0x42c80000;  // 100.0f
    at<u32>(t, 0x6c) = 0x42c80000;
    at<u32>(t, vtype::kPrev) = 0;
    at<u32>(t, 0x48) = 1;
    at<u32>(t, 0x5c) = 0x447a0000;  // 1000.0f
    at<u32>(t, 0x60) = 0xc2440000;  // -49.0f
    at<u32>(t, 0x68) = 0x3c23d70a;  // 0.01f
    at<u32>(t, 0x70) = 0x41f00000;  // 30.0f
    at<u32>(t, 0x74) = 0x428c0000;  // 70.0f
    at<u32>(t, 0xb4) = 0x41000000;  // 8.0f
    at<u32>(t, 0xb8) = 0x40d00000;  // 6.5f
    at<u32>(t, 0xbc) = 0x40800000;  // 4.0f
    at<u32>(t, 0xc0) = 0x3f800000;  // 1.0f
    at<u32>(t, 0xc4) = 0x3f59999a;  // 0.85f
    at<u32>(t, 0xc8) = 0x3e19999a;  // 0.15f
    at<u32>(t, 0xcc) = 0x3e4ccccd;  // 0.2f
    at<u32>(t, 0xd0) = 0x3f333333;  // 0.7f
    at<u32>(t, 0xd4) = 0x3f000000;  // 0.5f
    at<u32>(t, 0xd8) = 0x420c0000;  // 35.0f
    at<u32>(t, 0xdc) = 0x40a00000;  // 5.0f
    at<u32>(t, 0xe0) = 0x40400000;  // 3.0f
    at<u32>(t, 0xe4) = 0x3d4ccccd;  // 0.05f
    return t;
}

// 0x431460: the destructor body: out of the game's list, the world, the
// sound object (0x408b70, freed), the texture group and the three names
// freed (the textures, blueprint and engine sound are left).
inline void vehicletype_dtor_0x431460(void* t) {
    set_vtable(t, vtable_of(kVehicleTypeVtable, 0x43cb78));
    if (u8* n = ptr<u8>(t, vtype::kNext)) at<u32>(n, vtype::kPrev) = at<u32>(t, vtype::kPrev);
    if (u8* p = ptr<u8>(t, vtype::kPrev))
        at<u32>(p, vtype::kNext) = at<u32>(t, vtype::kNext);
    else
        at<u32>(ptr<u8>(t, vtype::kGame), game::kVehicleTypes) = at<u32>(t, vtype::kNext);
    if (CcWorld* w = ptr<CcWorld>(t, vtype::kWorld)) cc_delete(w);
    if (u8* s = ptr<u8>(t, vtype::kSoundObj)) {
        fn_0x408b70(s);
        ::operator delete(s);
    }
    if (GtTextureGroup* tg = ptr<GtTextureGroup>(t, vtype::kTextures)) cc_delete(tg);
    if (void* p = ptr<void>(t, vtype::kModel)) crt::free(p);
    if (void* p = ptr<void>(t, vtype::kFolder)) crt::free(p);
    if (void* p = ptr<void>(t, vtype::kStem)) crt::free(p);
}

// 0x431440 (flags): the scalar deleting destructor (slot 0).
inline void* PUX_THISCALL vehicletype_delete_0x431440(void* t, u32 flags) {
    vehicletype_dtor_0x431460(t);
    if (flags & 1) ::operator delete(t);
    return t;
}

// 0x431510: the byte +0x10 (loaded).
inline bool vehicletype_loaded_0x431510(void* t) { return at<u8>(t, vtype::kLoaded) != 0; }

// 0x431520 (slot 1): loads the type once. Vehicles\<f>\<s>.vcfg (magic
// PEV7) field by field (vcfg.md), the model name from its 32 bytes, the
// textures, the engine sound (.wav), +0x12 = the .avi opens, then the .ccf
// (LoadScene flags 0x2000) and its blueprint "root" (the scene deleted).
// False on a missing file, a bad magic, no scene or no "root".
inline bool PUX_THISCALL vehicletype_load_0x431520(void* t) {
    if (at<u8>(t, vtype::kLoaded)) return true;
    // The original's frame: the magic, the 32-byte name and the path buffer
    // in a row. The name is not NUL-terminated in the file: when its 32
    // bytes have no NUL, _strdup runs on into the path (reproduced).
    struct {
        u32 magic;
        char name[0x20];
        char path[0x104];
    } f;
    char* const folder = ptr<char>(t, vtype::kFolder);
    char* const stem = ptr<char>(t, vtype::kStem);
    crt::sprintf(f.path, exe::str(0x4425f0), folder, stem);  // "Vehicles\%s\%s.vcfg"
    crt::File* fp = crt::fopen(f.path, exe::str(0x440104));    // "rb"
    if (!fp) return false;
    f.magic = 0;
    crt::fread(&f.magic, 4, 1, fp);
    if (f.magic != 0x37564550) {  // 'PEV7'
        crt::fclose(fp);
        return false;
    }
    crt::fread(f.name, 1, 0x20, fp);
    if (void* p = ptr<void>(t, vtype::kModel)) crt::free(p);
    set_ptr(t, vtype::kModel, crt::strdup(f.name));
    crt::fread(&at<u8>(t, 0x11), 1, 1, fp);
    // the field offsets of the 29 fread calls, in the code's order
    static const unsigned kVec3[] = {0x78, 0x84, 0x90, 0x9c, 0xa8};
    static const unsigned kFloat[] = {0x5c, 0x60, 0xdc, 0xe0, 0xe4, 0x70, 0x74, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4,
                                      0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x68, 0x6c};
    for (unsigned off : kVec3) crt::fread(&at<u8>(t, off), 4, 3, fp);
    for (unsigned off : kFloat) crt::fread(&at<u8>(t, off), 4, 1, fp);
    crt::fclose(fp);
    GtTextureGroup* const tg = ptr<GtTextureGroup>(t, vtype::kTextures);
    set_ptr(t, 0x28, tg->LoadTexture(xstr(0x4425e0), folder, stem));  // "Vehicles\%s\%s"
    set_ptr(t, 0x2c, ptr<GtTextureGroup>(t, vtype::kTextures)->LoadTexture(xstr(0x4425cc), ptr<char>(t, vtype::kFolder),
                                                                          ptr<char>(t, vtype::kStem)));  // "...%s-logo"
    set_ptr(t, 0x30, ptr<GtTextureGroup>(t, vtype::kTextures)->LoadTexture(xstr(0x4425e0), ptr<char>(t, vtype::kFolder),
                                                                          ptr<char>(t, vtype::kFolder)));
    set_ptr(t, 0x34, ptr<GtTextureGroup>(t, vtype::kTextures)->LoadTexture(xstr(0x4425bc)));  // "General\Blink16"
    set_ptr(t, 0x38, ptr<GtTextureGroup>(t, vtype::kTextures)->LoadTexture(xstr(0x4425ac)));  // "General\Shadow"
    set_ptr(t, vtype::kSound, sound_load_0x408d30(ptr<void>(t, vtype::kSoundObj), exe::str(0x442598), ptr<char>(t, vtype::kFolder),
                                          ptr<char>(t, vtype::kStem)));  // "Vehicles\%s\%s.wav"
    crt::sprintf(f.path, exe::str(0x441d04), ptr<char>(t, vtype::kFolder), ptr<char>(t, vtype::kStem));  // "...%s.avi"
    crt::File* avi = crt::fopen(f.path, exe::str(0x440104));
    at<u8>(t, vtype::kVideo) = avi != nullptr;
    if (avi) crt::fclose(avi);
    crt::sprintf(f.path, exe::str(0x442584), ptr<char>(t, vtype::kFolder), ptr<char>(t, vtype::kStem));  // "...%s.ccf"
    CcLoadedScene* s = ptr<CcWorld>(t, vtype::kWorld)->LoadScene(f.path, ptr<GtTextureGroup>(t, vtype::kTextures), 0x2000, nullptr);
    if (!s) return false;
    set_ptr(t, vtype::kBlueprint, s->GetBlueprintByName(xstr(0x44226c)));  // "root"
    cc_delete(s);
    if (!at<u32>(t, vtype::kBlueprint)) return false;
    at<u8>(t, vtype::kLoaded) = 1;
    return true;
}

// 0x4318c0 (slot 2; id, spawn): loads the type, then a car (operator
// new(0x1250), 0x431900(type, game, id, spawn)); 0 if either fails.
inline void* PUX_THISCALL vehicletype_create_0x4318c0(void* t, u32 id, void* spawn) {
    if (!vcall<bool>(t, 1)) return nullptr;
    void* car = ::operator new(vehicle_alloc_size());  // 0x1250 (natively the Car's own size: vehicle.h)
    if (!car) return nullptr;
    return vehicle_ctor_0x431900<pux::cc::Real>(car, t, ptr<Game>(t, vtype::kGame), id, static_cast<const Spawn*>(spawn));
}

// ---- PackageType (0x4299f0..0x429c70) ---------------------------------------

void* PUX_THISCALL packagetype_delete_0x429ad0(void* t, u32 flags);
bool PUX_THISCALL packagetype_load_0x429bb0(void* t);
void* PUX_THISCALL packagetype_spawn_0x429c70(void* t, u32 id, void* spot, void* pickup, void* drop);
inline void* const kPackageTypeVtable[] = {
    slot(&packagetype_delete_0x429ad0),
    slot(&packagetype_load_0x429bb0),
    slot(&packagetype_spawn_0x429c70),
};

// 0x4299f0 (game, folder): not loaded, +0x11 = folder is "aftonbladet",
// the folder _strdup'd (unless null), a CcWorld, a texture group on the
// game's device (Packages\<p>\Textures, "."), no textures or blueprint,
// first in the game's list +0x1250.
inline void* packagetype_ctor_0x4299f0(void* t, Game* g, const char* name) {
    set_vtable(t, vtable_of(kPackageTypeVtable, 0x43ca34));
    at<u8>(t, ptype::kLoaded) = 0;
    const int r = crt::stricmp(name, exe::str(0x4418d8));  // "aftonbladet"
    at<u8>(t, ptype::kAftonbladet) = r == 0;
    set_ptr(t, ptype::kGame, g);
    set_ptr(t, ptype::kName, name ? crt::strdup(name) : nullptr);
    set_ptr(t, ptype::kWorld, cc_new<CcWorld>());
    GtTextureGroup* tg = cc_new<GtTextureGroup>(ptr<GtDevice>(ptr<u8>(t, ptype::kGame), game::kDevice));
    set_ptr(t, ptype::kTextures, tg);
    tg->AddSearchPath(xstr(0x44222c), ptr<char>(t, ptype::kName));  // "Packages\%s\Textures"
    ptr<GtTextureGroup>(t, ptype::kTextures)->AddSearchPath(xstr(0x440100));  // "."
    at<u32>(t, ptype::kTex64) = 0;
    at<u32>(t, ptype::kTex256) = 0;
    at<u32>(t, ptype::kBlueprint) = 0;
    at<u32>(t, ptype::kNext) = at<u32>(ptr<u8>(t, ptype::kGame), game::kPackageTypes);
    if (u8* n = ptr<u8>(t, ptype::kNext)) set_ptr(n, ptype::kPrev, t);
    set_ptr(ptr<u8>(t, ptype::kGame), game::kPackageTypes, t);
    at<u32>(t, ptype::kPrev) = 0;
    return t;
}

// 0x429af0: the destructor body: the world, the two textures and the
// texture group deleted (each field cleared), out of the game's list, the
// folder freed.
inline void packagetype_dtor_0x429af0(void* t) {
    set_vtable(t, vtable_of(kPackageTypeVtable, 0x43ca34));
    if (CcWorld* w = ptr<CcWorld>(t, ptype::kWorld)) cc_delete(w);
    at<u32>(t, ptype::kWorld) = 0;
    if (GtTextureReference* r = ptr<GtTextureReference>(t, ptype::kTex256)) cc_delete(r);
    at<u32>(t, ptype::kTex256) = 0;
    if (GtTextureReference* r = ptr<GtTextureReference>(t, ptype::kTex64)) cc_delete(r);
    at<u32>(t, ptype::kTex64) = 0;
    if (GtTextureGroup* tg = ptr<GtTextureGroup>(t, ptype::kTextures)) cc_delete(tg);
    at<u32>(t, ptype::kTextures) = 0;
    if (u8* n = ptr<u8>(t, ptype::kNext)) at<u32>(n, ptype::kPrev) = at<u32>(t, ptype::kPrev);
    if (u8* p = ptr<u8>(t, ptype::kPrev))
        at<u32>(p, ptype::kNext) = at<u32>(t, ptype::kNext);
    else
        at<u32>(ptr<u8>(t, ptype::kGame), game::kPackageTypes) = at<u32>(t, ptype::kNext);
    if (void* p = ptr<void>(t, ptype::kName)) crt::free(p);
}

// 0x429ad0 (flags): the scalar deleting destructor (slot 0).
inline void* PUX_THISCALL packagetype_delete_0x429ad0(void* t, u32 flags) {
    packagetype_dtor_0x429af0(t);
    if (flags & 1) ::operator delete(t);
    return t;
}

// 0x429bb0 (slot 1): loads the type once: Packages\<p>\<p>.ccf into its
// world, the blueprint "root", the textures <p>256 and <p>64. The loaded
// scene is never deleted (as the original).
inline bool PUX_THISCALL packagetype_load_0x429bb0(void* t) {
    if (at<u8>(t, ptype::kLoaded)) return true;
    char path[0x104];
    char* const name = ptr<char>(t, ptype::kName);
    crt::sprintf(path, exe::str(0x442274), name, name);  // "Packages\%s\%s.ccf"
    CcLoadedScene* s = ptr<CcWorld>(t, ptype::kWorld)->LoadScene(path, ptr<GtTextureGroup>(t, ptype::kTextures), 0, nullptr);
    if (!s) return false;
    set_ptr(t, ptype::kBlueprint, s->GetBlueprintByName(xstr(0x44226c)));  // "root"
    if (!at<u32>(t, ptype::kBlueprint)) return false;
    set_ptr(t, ptype::kTex256, ptr<GtTextureGroup>(t, ptype::kTextures)->LoadTexture(xstr(0x442258), ptr<char>(t, ptype::kName),
                                                                                    ptr<char>(t, ptype::kName)));  // "...%s256"
    set_ptr(t, ptype::kTex64, ptr<GtTextureGroup>(t, ptype::kTextures)->LoadTexture(xstr(0x442244), ptr<char>(t, ptype::kName),
                                                                                   ptr<char>(t, ptype::kName)));  // "...%s64"
    at<u8>(t, ptype::kLoaded) = 1;
    return true;
}

// 0x429c70 (slot 2; id, spot, pickup, drop): loads the type, then a
// PackageBody (operator new(0x120), 0x42a100(type, game, ...)); 0 if
// either fails.
inline void* PUX_THISCALL packagetype_spawn_0x429c70(void* t, u32 id, void* spot, void* pickup, void* drop) {
    if (!vcall<bool>(t, 1)) return nullptr;
    void* p = ::operator new(0x120);
    if (!p) return nullptr;
    return package_ctor_0x42a100(p, t, ptr<Game>(t, ptype::kGame), id, spot, pickup, drop);
}

// ---- the scans (0x4240a0..0x424430) -----------------------------------------

// 0x4240a0: each folder of Towns\ (not starting with '.') and each
// <town>-<variant>.tcfg in it (the name has a '-'): a Town (new 0x1f0) of
// (folder, the name after the first '-' without its last 5 characters,
// ".tcfg"), logged "Added Town". The Town links itself into the game.
inline void towns_scan_0x4240a0(Game* g) {
    crt::FindData d1, d2;
    char pattern[0x104];
    void* const h1 = crt::find_first(exe::str(0x441d94), &d1);  // "Towns\*.*"
    if (h1 == reinterpret_cast<void*>(-1)) return;
    do {
        if (!(d1.attributes & crt::kAttrDirectory) || d1.name[0] == '.') continue;
        crt::sprintf(pattern, exe::str(0x441d84), d1.name);  // "Towns\%s\*.tcfg"
        void* const h2 = crt::find_first(pattern, &d2);
        if (h2 == reinterpret_cast<void*>(-1)) continue;
        do {
            if (!crt::strchr(d2.name, '-')) continue;
            char town[0x101], variant[0x101];  // the original fills both with the first byte of "" (0x44264c) and zeros
            crt::memset(town, exe::str(0x44264c)[0], 1), crt::memset(town + 1, 0, 0x100);
            crt::memset(variant, exe::str(0x44264c)[0], 1), crt::memset(variant + 1, 0, 0x100);
            crt::strcpy(town, d1.name);
            crt::strcpy(variant, crt::strchr(d2.name, '-') + 1);
            const unsigned n = crt::strlen(variant);
            if (n < 4) continue;
            // n == 4 would write the byte below the buffer (the high byte of
            // the outer find handle in the original's frame); unreachable, as
            // a name matching *.tcfg ends in ".tcfg" (n >= 5).
            if (n >= 5) variant[n - 5] = 0;
            if (void* t = ::operator new(town::kSize)) town_ctor_0x42bfa0(t, g, town, variant);
            sys::log(g, exe::str(0x441d70), town, variant);  // "Added Town: %s(%s)"
        } while (crt::find_next(h2, &d2));
        crt::find_close(h2);
    } while (crt::find_next(h1, &d1));
    crt::find_close(h1);
}

// 0x4242a0: each folder of Vehicles\ (not starting with '.') and each
// *.vcfg in it: a VehicleType (new 0xe8) of (folder, the name up to its
// last '.'), loaded (slot 1; a null type is called anyway, as the
// original), logged "Added Vehicle: %s/%s" (", Loaded" when it loaded).
inline void vehicles_scan_0x4242a0(Game* g) {
    crt::FindData d1, d2;
    char pattern[0x104];
    void* const h1 = crt::find_first(exe::str(0x441dec), &d1);  // "Vehicles\*.*"
    if (h1 == reinterpret_cast<void*>(-1)) return;
    do {
        if (!(d1.attributes & crt::kAttrDirectory) || d1.name[0] == '.') continue;
        crt::sprintf(pattern, exe::str(0x441dd8), d1.name);  // "Vehicles\%s\*.vcfg"
        void* const h2 = crt::find_first(pattern, &d2);
        if (h2 == reinterpret_cast<void*>(-1)) continue;
        do {
            char stem[0x101];
            crt::memset(stem, exe::str(0x44264c)[0], 1), crt::memset(stem + 1, 0, 0x100);
            const char* dot = crt::strrchr(d2.name, '.');
            crt::strncpy(stem, d2.name, unsigned(reinterpret_cast<uintptr_t>(dot) - reinterpret_cast<uintptr_t>(d2.name)));
            void* t = ::operator new(vtype::kSize);
            if (t) t = vehicletype_ctor_0x431250(t, g, d1.name, stem);
            const bool loaded = vcall<bool>(t, 1);
            sys::log(g, exe::str(loaded ? 0x441db8 : 0x441da0), d1.name, d2.name);  // "Added Vehicle: %s/%s[, Loaded]"
        } while (crt::find_next(h2, &d2));
        crt::find_close(h2);
    } while (crt::find_next(h1, &d1));
    crt::find_close(h1);
}

// ---- Sponsor (0x42c6a0..0x42c865) -------------------------------------------
// Sponsor (0x1c; the game's list +0x1248): +0x00 next, +0x04 previous, +0x08
// the game, +0x0c name (_strdup), +0x10 the address of Sponsors\<name>.spn
// (_strdup; 0 without the file), +0x14 GtTextureGroup ("Sponsors"), +0x18
// its picture (GtTextureReference).

// 0x42c6a0 (game, name): at the head of the game's list, the name, a texture
// group on the game's device searching "Sponsors", no picture.
inline void* sponsor_ctor_0x42c6a0(void* o, Game* g, const char* name) {
    set_ptr(o, 0x8, g);
    at<u32>(o, 0x0) = at<u32>(g, game::kSponsors);
    if (u8* n = ptr<u8>(o, 0x0)) set_ptr(n, 0x4, o);
    set_ptr(ptr<u8>(o, 0x8), game::kSponsors, o);
    at<u32>(o, 0x4) = 0;
    set_ptr(o, 0xc, name ? crt::strdup(name) : nullptr);
    GtTextureGroup* tg = cc_new<GtTextureGroup>(ptr<GtDevice>(ptr<u8>(o, 0x8), game::kDevice));
    set_ptr(o, 0x14, tg);
    tg->AddSearchPath(xstr(0x443590));  // "Sponsors"
    at<u32>(o, 0x18) = 0;
    return o;
}

// 0x42c730: the destructor body: out of the game's list, the picture and the
// texture group deleted, the name and address freed.
inline void sponsor_dtor_0x42c730(void* o) {
    if (u8* n = ptr<u8>(o, 0x0)) at<u32>(n, 0x4) = at<u32>(o, 0x4);
    if (u8* p = ptr<u8>(o, 0x4))
        at<u32>(p, 0x0) = at<u32>(o, 0x0);
    else
        at<u32>(ptr<u8>(o, 0x8), game::kSponsors) = at<u32>(o, 0x0);
    if (GtTextureReference* r = ptr<GtTextureReference>(o, 0x18)) cc_delete(r);
    at<u32>(o, 0x18) = 0;
    if (GtTextureGroup* tg = ptr<GtTextureGroup>(o, 0x14)) cc_delete(tg);
    at<u32>(o, 0x14) = 0;
    if (void* s = ptr<void>(o, 0xc)) {
        crt::free(s);
        at<u32>(o, 0xc) = 0;
    }
    if (void* s = ptr<void>(o, 0x10)) {
        crt::free(s);
        at<u32>(o, 0x10) = 0;
    }
}

// 0x42c7c0: the picture (the name as LoadTexture's format; false when it does
// not load), then the address: the word after "Open: " in Sponsors\<name>.spn
// (fscanf, _strdup'd), or 0 without the file. True.
inline bool sponsor_load_0x42c7c0(void* o) {
    set_ptr(o, 0x18, ptr<GtTextureGroup>(o, 0x14)->LoadTexture(ptr<char>(o, 0xc)));
    if (!at<u32>(o, 0x18)) return false;
    char path[0x100], open[0x100];
#ifndef PUX_SUBST
    open[0] = 0;  // the original _strdup's whatever the stack holds when the scan fails; natively an empty string
#endif
    crt::sprintf(path, exe::str(0x4435ac), ptr<char>(o, 0xc));  // "Sponsors\%s.spn"
    crt::File* f = crt::fopen(path, exe::str(0x4435a8));        // "r"
    if (!f) {
        at<u32>(o, 0x10) = 0;
        return true;
    }
    crt::fscanf(f, exe::str(0x44359c), open);  // "Open: %s"
    set_ptr(o, 0x10, crt::strdup(open));
    crt::fclose(f);
    return true;
}

// 0x424df0: each Sponsors\*.gti: a sponsor (new 0x1c, 0x42c6a0(game, the
// name up to its last '.')), loaded (0x42c7c0; a null one too), logged
// "Added Sponsor" when it loaded. Then the game's sponsor (+0x12e4) is
// entry rand() % count of the list +0x1248 (no sponsor: a division by zero,
// as the original).
inline void sponsors_scan_0x424df0(Game* g) {
    crt::FindData d;
    void* const h = crt::find_first(exe::str(0x443094), &d);  // "Sponsors\*.gti"
    if (h == reinterpret_cast<void*>(-1)) return;
    do {
        char stem[0x101];
        crt::memset(stem, exe::str(0x44264c)[0], 1), crt::memset(stem + 1, 0, 0x100);
        const char* dot = crt::strrchr(d.name, '.');
        crt::strncpy(stem, d.name, unsigned(reinterpret_cast<uintptr_t>(dot) - reinterpret_cast<uintptr_t>(d.name)));
        void* s = ::operator new(0x1c);
        if (s) s = sponsor_ctor_0x42c6a0(s, g, stem);
        if (sponsor_load_0x42c7c0(s)) sys::log(g, exe::str(0x443080), d.name);  // "Added Sponsor: %s"
    } while (crt::find_next(h, &d));
    crt::find_close(h);
    int32_t n = 0;
    for (u8* e = nullptr;;) {
        e = e ? ptr<u8>(e, 0) : ptr<u8>(g, game::kSponsors);
        if (!e) break;
        ++n;
    }
    const int32_t r = crt::rand() % n;  // idiv
    u8* e = nullptr;
    for (int32_t i = 0;;) {
        e = e ? ptr<u8>(e, 0) : ptr<u8>(g, game::kSponsors);
        if (!e) break;
        if (!(i++ < r)) break;
    }
    set_ptr(g, game::kSponsor, e);
}

// 0x424430: each folder of Packages\ (not starting with '.'): a
// PackageType (new 0x2c) of it, loaded (slot 1; a null type is called
// anyway): logged "Added Package", or deleted (slot 0) if it did not load.
inline void packages_scan_0x424430(Game* g) {
    crt::FindData d;
    void* const h = crt::find_first(exe::str(0x441e10), &d);  // "Packages\*.*"
    if (h == reinterpret_cast<void*>(-1)) return;
    do {
        if (!(d.attributes & crt::kAttrDirectory) || d.name[0] == '.') continue;
        void* t = ::operator new(ptype::kSize);
        if (t) t = packagetype_ctor_0x4299f0(t, g, d.name);
        if (vcall<bool>(t, 1))
            sys::log(g, exe::str(0x441dfc), d.name);  // "Added Package: %s"
        else
            vcall<void*>(t, 0, u32(1));
    } while (crt::find_next(h, &d));
    crt::find_close(h);
}

}  // namespace pux::pue1::game
