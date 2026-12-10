#include "game/exe.h"

#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)  // the standalone exe: src/pickup/exe.cpp
#include <cstring>
#include <string>
#include <vector>

#include "formats/exe_data.h"

namespace pux::game::exe {

u8* g_copy = nullptr;

namespace {
std::string g_why;
}  // namespace

// The window from the folder's pux-exe.dat or its exe (formats/exe_data.h,
// which has each release's window and section checks).
bool load(const char* path) {
    namespace xd = pux::exe_data;
    const xd::Release& r = *xd::release_by_key("ptbr");
    std::vector<u8> w;
    if (r.first != kFirst || r.end != kEnd || !xd::window(xd::read(path), r, w, g_why)) return false;
    g_copy = static_cast<u8*>(::operator new(kEnd - kFirst));  // the arena
    std::memcpy(g_copy, w.data(), kEnd - kFirst);
    g_why.clear();
    return true;
}

const char* why() { return g_why.c_str(); }

}  // namespace pux::game::exe
#endif
