#include "web/music.h"

#include <emscripten.h>

#include <cstdlib>

// Module.puxMusic (web/pux.js): has(n), and read(n), a promise of a Uint8Array.
EM_JS(int, pux_web_music_has, (unsigned n), {
    const m = Module["puxMusic"];
    return m && m.has(n) ? 1 : 0;
});
// The track's file, kept on the JavaScript side until taken; its size, or 0.
EM_ASYNC_JS(unsigned, pux_web_music_fetch, (unsigned n), {
    const m = Module["puxMusic"];
    if (!m) return 0;
    try {
        const bytes = await m.read(n);
        if (!bytes) return 0;
        Module["puxMusicBytes"] = bytes;
        return bytes.length;
    } catch (e) {
        err(`music: track ${n}: ${e}`);
        return 0;
    }
});
// (to null: dropped)
EM_JS(void, pux_web_music_take, (unsigned char* to), {
    if (to) HEAPU8.set(Module["puxMusicBytes"], to);
    Module["puxMusicBytes"] = null;
});

namespace pux::web {

bool music_track(std::uint32_t n, std::uint8_t** data, std::uint32_t* size) {
    if (!data) return pux_web_music_has(n) != 0;
    const unsigned bytes = pux_web_music_fetch(n);
    if (!bytes) return false;
    auto* p = static_cast<std::uint8_t*>(std::malloc(bytes));
    if (!p) {
        pux_web_music_take(nullptr);
        return false;
    }
    pux_web_music_take(p);
    *data = p;
    *size = bytes;
    return true;
}

}  // namespace pux::web
