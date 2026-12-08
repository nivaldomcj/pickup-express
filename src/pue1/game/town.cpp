// The Town's constructor, destructor and scene unload (no floating point):
// docs in town.h.
#include "game/town.h"
#include "game/skid.h"
#include "game/game.h"
#include "game/entity.h"

namespace pux::pue1::game {

// 0x42bfa0 (game, town, variant): the Task base (0x42be80, id 0), the id by
// name (_stricmp: Country 1, Downtown 2, Chinatown 3, Docks 4, UpnDown 5,
// else 6), linked into the game's town list (+0x1240) before the first town
// with a higher id; the names _strdup'd ("<town>-<variant>", credits ""), a
// CcWorld, the texture group (Towns\<t>\Textures, Posters, General\Textures,
// "."), the images' group (Towns\<t>\Images-<v>: icon256, icon128,
// preview), the .tcfg defaults and lists cleared, then
// Towns\<t>\<t>-<v>.tcfg read field by field when its magic is PET0.
void* town_ctor_0x42bfa0(void* t, Game* g, const char* name, const char* variant) {
    task_ctor(t, g, 0);
    set_vtable(t, vtable_of(kTownVtable, 0x43cb10));
    if (!crt::stricmp(name, exe::str(0x4423d8)))  // "Suburb" (PT-BR's "Country")
        at<int32_t>(t, town::kId) = 1;
    else if (!crt::stricmp(name, exe::str(0x4423cc)))  // "Downtown"
        at<int32_t>(t, town::kId) = 2;
    else if (!crt::stricmp(name, exe::str(0x4423c0)))  // "Chinatown"
        at<int32_t>(t, town::kId) = 3;
    else if (!crt::stricmp(name, exe::str(0x4423b8)))  // "Docks"
        at<int32_t>(t, town::kId) = 4;
    else  // PUE1 has no UpnDown: the others are 5 (PT-BR: UpnDown 5, the others 6)
        at<int32_t>(t, town::kId) = 5;
    set_ptr(t, town::kGame, g);
    at<u32>(t, town::kNext) = at<u32>(g, game::kTowns);
    at<u32>(t, town::kPrev) = 0;
    while (u8* n = ptr<u8>(t, town::kNext)) {
        if (at<int32_t>(n, town::kId) > at<int32_t>(t, town::kId)) break;
        at<u32>(t, town::kPrev) = at<u32>(t, town::kNext);
        at<u32>(t, town::kNext) = at<u32>(n, town::kNext);
    }
    if (u8* n = ptr<u8>(t, town::kNext)) set_ptr(n, town::kPrev, t);
    if (u8* p = ptr<u8>(t, town::kPrev))
        set_ptr(p, town::kNext, t);
    else
        set_ptr(ptr<u8>(t, town::kGame), game::kTowns, t);
    at<u8>(t, town::kLoaded) = 0;
    set_ptr(t, town::kName, crt::strdup(name));
    char* const v = crt::strdup(variant);
    char buf[0x100];
    crt::sprintf(buf, exe::str(0x4423b0), ptr<char>(t, town::kName), v);  // "%s-%s"
    set_ptr(t, town::kVariant, v);
    set_ptr(t, town::kFullName, crt::strdup(buf));
    set_ptr(t, town::kCredits, crt::strdup(exe::str(0x44264c)));  // ""
    set_ptr(t, town::kWorld, cc_new<CcWorld>());
    at<u32>(t, town::kScene) = 0;
    GtTextureGroup* tg = cc_new<GtTextureGroup>(ptr<GtDevice>(ptr<u8>(t, town::kGame), game::kDevice));
    set_ptr(t, town::kTextures, tg);
    // PUE1 (0x42c18d..): "Posters" first, then the town's textures (PT-BR: the town's first)
    tg->AddSearchPath(xstr(0x4423a8));  // "Posters"
    ptr<GtTextureGroup>(t, town::kTextures)->AddSearchPath(xstr(0x442394), ptr<char>(t, town::kName));  // "Towns\%s\Textures"
    ptr<GtTextureGroup>(t, town::kTextures)->AddSearchPath(xstr(0x442380));  // "General\Textures"
    ptr<GtTextureGroup>(t, town::kTextures)->AddSearchPath(xstr(0x440100));  // "."
    at<u32>(t, 0x168) = 0;
    at<u32>(t, 0x16c) = 0;
    at<u32>(t, 0x170) = 0;
    GtTextureGroup* im = cc_new<GtTextureGroup>(ptr<GtDevice>(ptr<u8>(t, town::kGame), game::kDevice));
    set_ptr(t, town::kImages, im);
    im->AddSearchPath(xstr(0x44236c), ptr<char>(t, town::kName), ptr<char>(t, town::kVariant));  // "Towns\%s\Images-%s"
    // "icon256", "icon128", "preview", each given the town name as an unused argument
    set_ptr(t, 0x178, ptr<GtTextureGroup>(t, town::kImages)->LoadTexture(xstr(0x442364), ptr<char>(t, town::kName)));  // "icon256"
    set_ptr(t, 0x17c, ptr<GtTextureGroup>(t, town::kImages)->LoadTexture(xstr(0x44235c), ptr<char>(t, town::kName)));  // "icon128"
    set_ptr(t, 0x180, ptr<GtTextureGroup>(t, town::kImages)->LoadTexture(xstr(0x442354), ptr<char>(t, town::kName)));
    // the .tcfg defaults (immediates of the code)
    at<float>(t, 0x124) = 0.0f;
    at<float>(t, 0x128) = 0.0f;
    at<float>(t, 0x12c) = 1.0f;
    at<float>(t, 0x130) = 1.0f;
    at<int32_t>(t, 0x134) = 0;
    at<u8>(t, 0x138) = 0;
    at<u8>(t, 0x139) = 0;
    at<u8>(t, 0x13a) = 0;
    at<float>(t, 0x13c) = 150.0f;
    at<float>(t, 0x140) = 5.0f;
    at<u8>(t, 0x144) = 0;
    at<u8>(t, 0x145) = 1;
    at<u8>(t, 0x146) = 1;
    at<u8>(t, 0x147) = 1;
    const unsigned kCleared[] = {0x58,  0x5c,  0x60,  0x68,  0x6c,  0x70,  0x74,  0x78,  0x184, 0x18c, 0x190, 0x188,
                                 0x19c, 0x1a0, 0x1a4, 0x1a8, 0x1ac, 0x1b0, 0x1b4, 0x1b8, 0x1bc, 0x1c0, 0x1c4, 0x1c8,
                                 0x1cc, 0x1d0, 0x1d4, 0x1d8, 0x194, 0x198, 0x11c, 0x1dc, 0x1e0, 0x1e4, 0x1e8};
    for (unsigned off : kCleared) at<u32>(t, off) = 0;
    char path[0x100];
    crt::sprintf(path, exe::str(0x442340), ptr<char>(t, town::kName), ptr<char>(t, town::kName),
                 ptr<char>(t, town::kVariant));  // "Towns\%s\%s-%s.tcfg"
    crt::File* f = crt::fopen(path, exe::str(0x440104));  // "rb"
    if (!f) return t;
    u32 magic = 0;
    crt::fread(&magic, 4, 1, f);
    if (magic == 0x30544550) {  // 'PET0'
        // The original reads the 64 credit bytes into a stack buffer that
        // overlaps the path and has no terminator of its own; here one is
        // kept after them.
        char credits[0x41];
        credits[0x40] = 0;
        crt::fread(&at<u8>(t, 0x145), 1, 1, f);
        crt::fread(&at<u8>(t, 0x146), 1, 1, f);
        crt::fread(&at<u8>(t, 0x147), 1, 1, f);
        crt::fread(&at<u8>(t, 0x12c), 4, 2, f);
        crt::fread(&at<u8>(t, 0x124), 4, 2, f);
        crt::fread(&at<u8>(t, 0x134), 4, 1, f);
        crt::fread(&at<u8>(t, 0x138), 1, 1, f);
        crt::fread(&at<u8>(t, 0x139), 1, 1, f);
        crt::fread(&at<u8>(t, 0x13a), 1, 1, f);
        crt::fread(&at<u8>(t, 0x13c), 4, 1, f);
        crt::fread(&at<u8>(t, 0x140), 4, 1, f);
        crt::fread(credits, 1, 0x40, f);
        if (void* c = ptr<void>(t, town::kCredits)) crt::free(c);
        set_ptr(t, town::kCredits, crt::strdup(credits));
    }
    crt::fclose(f);
    return t;
}

// 0x42c510: the scene unloaded (0x42cb90), the images' group deleted (the
// other group +0x164 and the world are not: leaked, as the original), out
// of the game's town list, the four strings freed, then the Task's
// destructor (0x42bf60).
void town_dtor_0x42c510(void* t) {
    set_vtable(t, vtable_of(kTownVtable, 0x43cb10));
    obj_0x42cb90(t);
    if (GtTextureGroup* im = ptr<GtTextureGroup>(t, town::kImages)) cc_delete(im);
    if (u8* n = ptr<u8>(t, town::kNext)) at<u32>(n, town::kPrev) = at<u32>(t, town::kPrev);
    if (u8* p = ptr<u8>(t, town::kPrev))
        at<u32>(p, town::kNext) = at<u32>(t, town::kNext);
    else
        at<u32>(ptr<u8>(t, town::kGame), game::kTowns) = at<u32>(t, town::kNext);
    const unsigned kStrings[] = {town::kCredits, town::kFullName, town::kVariant, town::kName};
    for (unsigned off : kStrings)
        if (void* s = ptr<void>(t, off)) crt::free(s);
    task_dtor(t);
}

// 0x42c4f0 (flags), slot 0: the destructor, operator delete with flag 1.
void* PUX_THISCALL town_delete_0x42c4f0(void* t, u32 flags) {
    town_dtor_0x42c510(t);
    if (flags & 1) ::operator delete(t);
    return t;
}

namespace {
// Deletes every object of a list through slot 0 (each unlinks itself, so
// the head is read again), the count cleared after each when given.
void delete_all(void* t, unsigned head, unsigned count) {
    while (void* o = ptr<void>(t, head)) {
        vcall<void*>(o, 0, 1u);
        if (count) at<u32>(t, count) = 0;
    }
}
}  // namespace

// 0x42cb90: the cars and package bodies deleted; each skid mark (+0x1e4)
// unlinked from its town's list (count +0x1e0 lowered), its texture layers
// released and its reference chain deleted (0x430e90), freed; the objects
// of +0x1d4 and of the marker lists deleted (their counts cleared); the
// three textures, the scene, the world and the AI graph freed; a new
// CcWorld, the texture group flushed, the blueprints, instances, room and
// backdrop cleared, +0x1dc = 0 and the scene marked unloaded.
void obj_0x42cb90(void* t) {
    delete_all(t, town::kCars, 0);
    delete_all(t, town::kPackages, 0);
    while (u8* e = ptr<u8>(t, 0x1e4)) {
        u8* const owner = ptr<u8>(e, 4);
        if (ptr<u8>(owner, 0x1e4) == e) {
            at<u32>(owner, 0x1e4) = at<u32>(e, 0);
        } else {
            u8* q = ptr<u8>(owner, 0x1e4);
            while (ptr<u8>(q, 0) != e) q = ptr<u8>(q, 0);
            at<u32>(q, 0) = at<u32>(e, 0);
        }
        --at<int32_t>(ptr<u8>(e, 4), 0x1e0);
        for (CcTexLayerReference* r = ptr<CcTexLayerReference>(e, 0x10); r; r = r->next) static_cast<CcTexLayer*>(r->layer)->Release();
        if (void* r = ptr<void>(e, 0x10)) skidseg_delete_0x430e90(r, 1);
        at<u32>(e, 0x10) = 0;
        ::operator delete(e);
    }
    delete_all(t, 0x1d4, 0);
    delete_all(t, 0x1cc, 0x1d0);
    delete_all(t, town::kFuels, 0x1c8);
    delete_all(t, town::kAiPoints, 0x1c0);
    delete_all(t, town::kDrops, 0x1b8);
    delete_all(t, 0x194, 0x198);
    delete_all(t, town::kPickups, 0x1b0);
    delete_all(t, town::kSpawns, 0x1a8);
    delete_all(t, town::kAnims, 0x1a0);
    const unsigned kTextureFields[] = {0x170, 0x16c, 0x168};
    for (unsigned off : kTextureFields) {
        if (GtTextureReference* r = ptr<GtTextureReference>(t, off)) cc_delete(r);
        at<u32>(t, off) = 0;
    }
    if (CcLoadedScene* s = ptr<CcLoadedScene>(t, town::kScene)) cc_delete(s);
    at<u32>(t, town::kScene) = 0;
    if (CcWorld* w = ptr<CcWorld>(t, town::kWorld)) cc_delete(w);
    at<u32>(t, town::kWorld) = 0;
    if (void* gr = ptr<void>(t, town::kGraph)) {
        aigraph_free_0x40dd70(gr);
        ::operator delete(gr);
    }
    at<u32>(t, town::kGraph) = 0;
    set_ptr(t, town::kWorld, cc_new<CcWorld>());
    ptr<GtTextureGroup>(t, town::kTextures)->Flush();
    const unsigned kCleared[] = {0x5c, 0x60, 0x68, 0x6c, 0x70, 0x74, 0x64, 0x58, 0x1dc};
    for (unsigned off : kCleared) at<u32>(t, off) = 0;
    at<u8>(t, town::kLoaded) = 0;
}

}  // namespace pux::pue1::game
