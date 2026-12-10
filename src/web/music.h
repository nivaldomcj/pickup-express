// The CD music on the web page's first visit (ROADMAP 10.7.5, docs/port/web.md):
// the game's tracks read straight from the image the player dropped, while the
// page's workers save them as Ogg Vorbis for later visits.
#pragma once

#include <cstdint>

namespace pux::web {

// The CD emulation's reader (cdemu::set_reader): track n's samples as a WAV file
// (malloc'd) from the page's Module.puxMusic, which reads the image's spans with
// File.slice; with data null, whether the page has track n.
bool music_track(std::uint32_t n, std::uint8_t** data, std::uint32_t* size);

}  // namespace pux::web
