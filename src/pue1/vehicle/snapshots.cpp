// pxrec's PXSNAP records (src/pxrec/pxrec.cpp): 14 VEHPRE, 15 VEHPOST, 16 MEM, 17 ROOMS.
#include "vehicle/snapshots.h"

#include <cstdio>
#include <cstring>

namespace pux::pue1::vehicle {

const Block* Update::find(Mem tag, uint32_t addr, bool post_block) const {
    for (const Block& b : post_block ? after : before)
        if (b.tag == tag && (!addr || b.addr == addr)) return &b;
    return nullptr;
}

bool read_snapshots(const std::string& path, Snapshots& out, std::string& err) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return err = "cannot open " + path, false;
    std::vector<uint8_t> data;
    uint8_t buf[1 << 16];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.insert(data.end(), buf, buf + n);
    std::fclose(f);
    if (data.size() < 4 || std::memcmp(data.data(), "PXR1", 4)) return err = path + ": not a pxrec recording", false;
    Update* open = nullptr;  // between VEHPRE and VEHPOST
    for (size_t pos = 4; pos + 8 <= data.size();) {
        const uint8_t type = data[pos], dev = data[pos + 1];
        const unsigned size = unsigned(data[pos + 2]) | unsigned(data[pos + 3]) << 8;
        uint32_t value;
        std::memcpy(&value, &data[pos + 4], 4);
        pos += 8;
        if (pos + size > data.size()) break;
        const uint8_t* p = &data[pos];
        pos += size;
        if (type == 14) {
            out.updates.push_back({});
            open = &out.updates.back();
            open->car = value;
            open->pre.assign(p, p + size);
        } else if (type == 15 && open) {
            open->post.assign(p, p + size);
        } else if (type == 16) {
            const Mem tag = Mem(dev & 0x7f);
            if (tag == Mem::Gears) {
                out.gears.assign(p, p + size);
            } else if (tag == Mem::Record) {
                out.records[value].assign(p, p + size);
            } else if (open) {
                Block b{tag, value, std::vector<uint8_t>(p, p + size)};
                if (dev & 0x80) {
                    open->after.push_back(std::move(b));
                } else if (open->post.empty()) {
                    open->before.push_back(std::move(b));
                }
            }
        } else if (type == 17) {
            for (unsigned i = 0; i + 8 <= size; i += 8) {
                uint32_t room;
                int32_t ref;
                std::memcpy(&room, p + i, 4);
                std::memcpy(&ref, p + i + 4, 4);
                if (!i) out.world = room;
                out.room_refs[room] = ref;
            }
        }
    }
    if (out.updates.empty()) return err = path + ": no vehicle snapshots (recorded with PXSNAP?)", false;
    return true;
}

}  // namespace pux::pue1::vehicle
