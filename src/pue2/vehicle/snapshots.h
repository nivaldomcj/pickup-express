// Vehicle snapshots recorded in the original game by pxrec (PXSNAP;
// docs/dev/replay.md), grouped by update: the car before and after, and the
// blocks around it (docs/game/vehicle.md, "What offline verification has to
// capture"). The data comes from the game: read it from the player's own
// recordings, never ship it.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace pux::pue2::vehicle {

enum class Mem : uint8_t { Wheel = 1, Object, Driver, Game, Level, Record, Pump, PumpNode, Gears };

struct Block {
    Mem tag;
    uint32_t addr;  // in the original's memory
    std::vector<uint8_t> bytes;
};

struct Update {
    uint32_t car = 0;                     // the car's address in the original
    std::vector<uint8_t> pre, post;       // its 0x1250 bytes
    std::vector<Block> before, after;     // R_MEM, without / with the 0x80 flag
    // The first block before the update with this tag and address (or any address: 0), or null.
    const Block* find(Mem tag, uint32_t addr = 0, bool post_block = false) const;
};

struct Snapshots {
    std::vector<Update> updates;
    std::map<uint32_t, int32_t> room_refs;  // CcRoom* in the original -> .ccf reference
    uint32_t world = 0;                     // the first room listed
    std::map<uint32_t, std::vector<uint8_t>> records;  // vehicle records by address (written once)
    std::vector<uint8_t> gears;             // 0x443a20, 16 bytes
};

// Reads a PXR1 recording; false (and why in err) if it is not one or has no snapshots.
bool read_snapshots(const std::string& path, Snapshots& out, std::string& err);

inline uint32_t word(const std::vector<uint8_t>& b, unsigned off) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) v = v << 8 | b[off + unsigned(i)];
    return v;
}

}  // namespace pux::pue2::vehicle
