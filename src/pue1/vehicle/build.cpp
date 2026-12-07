// The vehicle record (build.h): 0x432660's defaults and 0x432930's data part
// (analysis/pickup-exe/vehicle/asm/432660.raw, 432930.raw). Native engine
// code: the C++ standard library, the disc read by path, names matched the
// way the game finds them on Windows (formats/files.h).
#include "vehicle/build.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "cc/gttexture.h"
#include "cc/loaded.h"
#include "cc/room.h"
#include "formats/files.h"

namespace pux::pue1::vehicle {

namespace {

void copy_name(char* dst, std::size_t n, const char* src) {
    std::snprintf(dst, n, "%s", src ? src : "");
}

std::string disc_file(const char* disc, const std::string& rel) {
    if (auto p = pux::find_path(disc, rel)) return p->string();
    return std::string(disc) + "/" + rel;
}

bool exists(const std::string& p) {
    if (std::FILE* f = std::fopen(p.c_str(), "rb")) {
        std::fclose(f);
        return true;
    }
    return false;
}

}  // namespace

VehicleRecord::~VehicleRecord() {  // 0x432870 (the sound object and strings aside)
    delete world;
    delete textures;
}

void init_vehicle_record(VehicleRecord& r, const char* folder, const char* stem) {
    std::memset(r.raw, 0, sizeof r.raw);
    copy_name(r.stem, sizeof r.stem, stem);      // +0x14
    copy_name(r.folder, sizeof r.folder, folder);  // +0x18
    copy_name(r.model, sizeof r.model, stem);    // +0x1c
    // +0x20 CcWorld, +0x24 GtTextureGroup(game +0x12e8 device) with the search
    // paths Vehicles\%s\Textures, ".", General\Textures: load_vehicle_model.
    // +0x28..+0x3c = 0, +0x40 sound object (game +0x12f0 slot 0x24), +0x44 = 0.
    r.set<uint8_t>(0x10, 0);
    r.set<uint8_t>(0x11, 0);
    r.set<int32_t>(0x4c, 3);
    r.set<int32_t>(0x50, 3);
    r.set<int32_t>(0x54, 3);
    r.set<int32_t>(0x58, 3);
    r.set<uint32_t>(0x64, 0x42c80000u);  // 100.0 initial fuel (not in the .vcfg)
    r.set<uint32_t>(0x6c, 0x42c80000u);  // 100.0
    r.set<int32_t>(0x48, 1);
    r.set<uint32_t>(0x5c, 0x447a0000u);  // 1000.0
    r.set<uint32_t>(0x60, 0xc2440000u);  // -49.0
    r.set<uint32_t>(0x68, 0x3c23d70au);  // 0.01
    r.set<uint32_t>(0x70, 0x41f00000u);  // 30.0
    r.set<uint32_t>(0x74, 0x428c0000u);  // 70.0
    r.set<uint32_t>(0xb4, 0x41000000u);  // 8.0
    r.set<uint32_t>(0xb8, 0x40d00000u);  // 6.5
    r.set<uint32_t>(0xbc, 0x40800000u);  // 4.0
    r.set<uint32_t>(0xc0, 0x3f800000u);  // 1.0
    r.set<uint32_t>(0xc4, 0x3f59999au);  // 0.85
    r.set<uint32_t>(0xc8, 0x3e19999au);  // 0.15
    r.set<uint32_t>(0xcc, 0x3e4ccccdu);  // 0.2
    r.set<uint32_t>(0xd0, 0x3f333333u);  // 0.7
    r.set<uint32_t>(0xd4, 0x3f000000u);  // 0.5
    r.set<uint32_t>(0xd8, 0x420c0000u);  // 35.0
    r.set<uint32_t>(0xdc, 0x40a00000u);  // 5.0
    r.set<uint32_t>(0xe0, 0x40400000u);  // 3.0
    r.set<uint32_t>(0xe4, 0x3d4ccccdu);  // 0.05
}

bool load_vehicle_model(const char* disc, VehicleRecord& r) {
    if (!r.world) r.world = new CcWorld;
    if (!r.textures) r.textures = new GtTextureGroup(nullptr);
    const std::string p = disc_file(disc, std::string("Vehicles/") + r.folder + "/" + r.stem + ".ccf");
    // In the arena (operator new), as src/cc may keep pointers into it.
    char* const path = new char[p.size() + 1];
    std::memcpy(path, p.c_str(), p.size() + 1);
    CcLoadedScene* const scene = r.world->LoadScene(path, r.textures, 0x2000, nullptr);
    delete[] path;
    if (!scene) return false;
    char root[] = "root";
    r.blueprint = scene->GetBlueprintByName(root);
    delete scene;  // ~CcLoadedScene + operator delete (the entities stay in the world)
    if (!r.blueprint) return false;
    r.set<uint8_t>(0x10, 1);
    return true;
}

bool load_vehicle_record(const char* disc, const char* folder, const char* stem, VehicleRecord& out, bool model) {
    init_vehicle_record(out, folder, stem);
    std::FILE* f = std::fopen(disc_file(disc, std::string("Vehicles/") + folder + "/" + stem + ".vcfg").c_str(), "rb");
    if (!f) return false;
    // fread field by field, in the loader's order; the reads are not checked
    // (a short file leaves the defaults; a partly read element is not modelled).
    auto rd = [f, &out](unsigned off, unsigned count) {
        uint8_t b[12];
        const std::size_t n = std::fread(b, 4, count, f);
        std::memcpy(out.raw + off, b, n * 4);
    };
    uint32_t magic = 0;
    if (std::fread(&magic, 4, 1, f) != 1 || magic != 0x37564550u) {  // 'PEV7'
        std::fclose(f);
        return false;
    }
    char name[33] = {};
    (void)std::fread(name, 1, 32, f);  // unchecked, as the original
    copy_name(out.model, sizeof out.model, name);  // +0x1c = _strdup(name)
    {
        uint8_t b = 0;
        if (std::fread(&b, 1, 1, f) == 1) out.raw[0x11] = b;
    }
    rd(0x78, 3);
    rd(0x84, 3);
    rd(0x90, 3);
    rd(0x9c, 3);
    rd(0xa8, 3);
    rd(0x5c, 1);
    rd(0x60, 1);
    rd(0xdc, 1);
    rd(0xe0, 1);
    rd(0xe4, 1);
    rd(0x70, 1);
    rd(0x74, 1);
    rd(0xb4, 1);
    rd(0xb8, 1);
    rd(0xbc, 1);
    rd(0xc0, 1);
    rd(0xc4, 1);
    rd(0xc8, 1);
    rd(0xcc, 1);
    rd(0xd0, 1);
    rd(0xd4, 1);
    rd(0xd8, 1);
    rd(0x48, 1);
    rd(0x4c, 1);
    rd(0x50, 1);
    rd(0x54, 1);
    rd(0x58, 1);
    rd(0x68, 1);
    rd(0x6c, 1);
    std::fclose(f);
    // textures, the engine sound: not ported (build.h)
    out.raw[0x12] = exists(disc_file(disc, std::string("Vehicles/") + out.folder + "/" + out.stem + ".avi")) ? 1 : 0;
    if (!model) return true;
    return load_vehicle_model(disc, out);
}

}  // namespace pux::pue1::vehicle
