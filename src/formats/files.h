// File access for the extracted disc: reading files and finding names the way
// the game does on Windows (case-insensitive), across file systems that store
// accented names differently (.ccf names are Latin-1; macOS stores UTF-8 NFD).
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace pux {

std::vector<uint8_t> read_file(const std::filesystem::path& p);  // throws on error

// Lower-case ASCII skeleton of a name: accents dropped (ä -> a), so a Latin-1
// name from a .ccf and a UTF-8 NFC/NFD file name compare equal.
std::string name_key_latin1(const std::string& latin1);
std::string name_key_utf8(const std::string& utf8);

// Entry of dir whose name matches `name_latin1` (case/accent-insensitive).
std::optional<std::filesystem::path> find_in_dir(const std::filesystem::path& dir,
                                                 const std::string& name_latin1);

// Same for a relative path like "Towns/Country/Textures": each part matched.
std::optional<std::filesystem::path> find_path(const std::filesystem::path& root,
                                               const std::string& rel_latin1);

// A path from a Latin-1 string (the game's names), its bytes turned into UTF-8: a name
// with an accent no file has yet (a probe that misses, a file to create) gets its
// accented UTF-8 form instead of raw bytes, which Windows' narrow-to-wide
// conversion (a UTF-8 code page) rejects with an exception.
std::filesystem::path path_latin1(const std::string& latin1);

}  // namespace pux
