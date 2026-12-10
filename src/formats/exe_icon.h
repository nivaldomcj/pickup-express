// The icon of a Windows program, read from its resources: the game's own
// (Pickup.exe's group 104: 48 x 48 and 32 x 32 in 256 colours, 16 x 16 in 16),
// for the native game's window and the Linux desktop entry, and the .ico
// pux-install writes from it. Read at run time from the player's copy; nothing
// of it is kept in our sources.
#pragma once

#include <cstdint>
#include <vector>

namespace pux {

struct IconImage {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // w * h * 4, top row first, straight alpha
};

// The images of the PE file's first icon group (RT_GROUP_ICON -> RT_ICON),
// largest first. Windows' DIB icons (BI_RGB, 1/4/8/24/32 bits; the AND mask
// gives the transparency below 32 bits); PNG images and anything malformed are
// skipped: an empty list, never an exception.
std::vector<IconImage> exe_icons(const std::vector<uint8_t>& pe);

// The PE file's first icon group as an .ico file, the images byte for byte
// (for a Windows build's own icon resource, linked in on the player's machine);
// empty when there is none.
std::vector<uint8_t> exe_icon_file(const std::vector<uint8_t>& pe);

// The images of an .ico file (as exe_icon_file writes them: pux-install's
// pux-icon.ico), largest first; the same DIB images as exe_icons, the rest
// skipped.
std::vector<IconImage> ico_icons(const std::vector<uint8_t>& ico);

// An image as a PNG file (8-bit RGBA; the data in stored deflate blocks: no
// compression, no zlib).
std::vector<uint8_t> png_of(const IconImage& image);

}  // namespace pux
