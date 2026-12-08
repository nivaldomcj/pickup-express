#include "game/game.h"
#include "game/crt.h"

#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)  // the standalone exe: msvcrt (crt.h)
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace pux::pue1::game::crt {
unsigned rand_state = 1;
int sprintf(char* out, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsprintf(out, fmt, ap);
    va_end(ap);
    return n;
}
int strcmp(const char* a, const char* b) { return std::strcmp(a, b); }
int stricmp(const char* a, const char* b) {
    // msvcrt's _stricmp compares lowercased bytes (C locale)
    for (;; ++a, ++b) {
        const int x = std::tolower(static_cast<unsigned char>(*a)), y = std::tolower(static_cast<unsigned char>(*b));
        if (x != y || !x) return x - y;
    }
}
char* strcpy(char* d, const char* s) { return std::strcpy(d, s); }
char* strcat(char* d, const char* s) { return std::strcat(d, s); }
unsigned strlen(const char* s) { return unsigned(std::strlen(s)); }
void* memset(void* d, int c, unsigned n) { return std::memset(d, c, n); }
void* memcpy(void* d, const void* s, unsigned n) { return std::memcpy(d, s, n); }
}  // namespace pux::pue1::game::crt
#endif

// ---- town, scene, markers & content lists (area: town) ----------------------
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "formats/files.h"

extern "C" char* cc_strdup(const char* s);  // src/cc/native/platform.cpp: in the arena
extern "C" void cc_free(void* p);

namespace pux::pue1::game::crt {
namespace {
// "Towns\\Country\\x.tcfg" -> the file under game_dir (names matched as
// Windows does), or the path as given with '/' when a part is missing.
std::filesystem::path resolve(const char* path) {
    // PUE1's settings file is the absolute C:\Pickup.cfg (0x4417e4): a path with a
    // drive goes to the user's folder (where PT-BR keeps its PickupExpress.cfg:
    // the two names differ, so both releases' settings live side by side).
    if (std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' && (path[2] == '\\' || path[2] == '/')) {
        std::string rel(path + 3);
        std::replace(rel.begin(), rel.end(), '\\', '/');
        const char* base = user_dir ? user_dir : game_dir;
        if (auto p = pux::find_path(base, rel)) return *p;
        return std::filesystem::path(base) / pux::path_latin1(rel);
    }
    std::string rel(path);
    std::replace(rel.begin(), rel.end(), '\\', '/');
    const char* base = base_dir(path);
    if (auto p = pux::find_path(base, rel)) return *p;
    return std::filesystem::path(base) / pux::path_latin1(rel);
}
bool wild(const char* p, const char* s) {  // FindFirstFileA's * and ?, case-insensitive
    if (!*p) return !*s;
    if (*p == '*') return wild(p + 1, s) || (*s && wild(p, s + 1));
    if (!*s) return false;
    if (*p != '?' && std::tolower(static_cast<unsigned char>(*p)) != std::tolower(static_cast<unsigned char>(*s))) return false;
    return wild(p + 1, s + 1);
}
// A FindFirstFileA pattern against a name: a pattern ending in ".*" also
// matches names without an extension ("*.*" matches "Cars"), as Windows does.
bool match(const std::string& pat, const char* name) {
    if (wild(pat.c_str(), name)) return true;
    const size_t n = pat.size();
    return n >= 2 && pat.compare(n - 2, 2, ".*") == 0 && !std::strchr(name, '.') && wild(pat.substr(0, n - 2).c_str(), name);
}
struct Find {
    std::vector<std::pair<std::string, bool>> names;  // name, directory
    size_t next = 0;
};
void fill(const Find& f, size_t i, FindData* d) {
    std::memset(d, 0, sizeof *d);
    d->attributes = f.names[i].second ? kAttrDirectory : 0x80u;  // FILE_ATTRIBUTE_NORMAL
    std::snprintf(d->name, sizeof d->name, "%s", f.names[i].first.c_str());
}
}  // namespace

const char* game_dir = ".";
const char* user_dir = nullptr;
const char* base_dir(const char* path) {
    static constexpr char kShots[] = "screenshots";  // 0x441cc4, any case
    size_t i = 0;
    for (; kShots[i] && std::tolower(static_cast<unsigned char>(path[i])) == kShots[i]; ++i) {}
    const bool shots = !kShots[i] && (!path[i] || path[i] == '\\' || path[i] == '/');
    return shots && user_dir ? user_dir : game_dir;
}
char* strdup(const char* s) { return cc_strdup(s); }
void free(void* p) { cc_free(p); }
// msvcrt's text mode ("r", "rt": a read without 'b' or '+'): CR LF read as LF
// and Ctrl-Z ending the file (Menu\Help.txt, the .lang file and the .tcfg
// files have CR LF ends). The translated bytes are served from a temporary
// file, so ftell / fseek count them (the game only sizes buffers with them).
File* fopen(const char* path, const char* mode) {
    std::FILE* f = std::fopen(resolve(path).string().c_str(), mode);
    if (!f || mode[0] != 'r' || std::strchr(mode, 'b') || std::strchr(mode, '+')) return reinterpret_cast<File*>(f);
    std::vector<char> in;
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) in.insert(in.end(), buf, buf + n);
    std::fclose(f);
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size() && in[i] != 0x1a; ++i)
        if (!(in[i] == '\r' && i + 1 < in.size() && in[i + 1] == '\n')) out += in[i];
    std::FILE* t = std::tmpfile();
    if (!t) return nullptr;
    std::fwrite(out.data(), 1, out.size(), t);
    std::rewind(t);
    return reinterpret_cast<File*>(t);
}
unsigned fread(void* d, unsigned size, unsigned n, File* f) { return unsigned(std::fread(d, size, n, reinterpret_cast<std::FILE*>(f))); }
int fclose(File* f) { return std::fclose(reinterpret_cast<std::FILE*>(f)); }
char* fgets(char* s, int n, File* f) { return std::fgets(s, n, reinterpret_cast<std::FILE*>(f)); }
int fscanf(File* f, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vfscanf(reinterpret_cast<std::FILE*>(f), fmt, ap);
    va_end(ap);
    return n;
}
bool feof(File* f) { return std::feof(reinterpret_cast<std::FILE*>(f)) != 0; }
char* strstr(const char* s, const char* sub) { return const_cast<char*>(std::strstr(s, sub)); }
int32_t strtol(const char* s, char** end, int base) {
    const long long v = std::strtoll(s, end, base);  // then msvcrt's 32-bit range (LONG_MIN / LONG_MAX)
    return v > 0x7fffffffLL ? 0x7fffffff : v < -0x80000000LL ? int32_t(-0x7fffffff - 1) : int32_t(v);
}
char* strchr(const char* s, int c) { return const_cast<char*>(std::strchr(s, c)); }
char* strrchr(const char* s, int c) { return const_cast<char*>(std::strrchr(s, c)); }
char* strncpy(char* d, const char* s, unsigned n) { return std::strncpy(d, s, n); }
int strncmp(const char* a, const char* b, unsigned n) { return std::strncmp(a, b, n); }
int strnicmp(const char* a, const char* b, unsigned n) {
    for (; n; --n, ++a, ++b) {
        const int x = std::tolower(static_cast<unsigned char>(*a)), y = std::tolower(static_cast<unsigned char>(*b));
        if (x != y || !x) return x - y;
    }
    return 0;
}
char* strlwr(char* s) {
    for (char* p = s; *p; ++p) *p = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));
    return s;
}
void* find_first(const char* pattern, FindData* d) {
    std::string pat(pattern), dir;
    if (const size_t k = pat.find_last_of('\\'); k != std::string::npos) dir = pat.substr(0, k), pat = pat.substr(k + 1);
    std::replace(dir.begin(), dir.end(), '\\', '/');
    std::filesystem::path base(game_dir);
    if (!dir.empty()) {
        auto p = pux::find_path(game_dir, dir);
        if (!p) return reinterpret_cast<void*>(-1);
        base = *p;
    }
    auto* f = new Find;
    for (const char* dots : {".", ".."})
        if (match(pat, dots)) f->names.emplace_back(dots, true);
    std::vector<std::pair<std::string, bool>> found;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(base, ec)) {
        const std::u8string u = e.path().filename().u8string();  // UTF-8 on every platform
        const std::string name(u.begin(), u.end());
        if (match(pat, name.c_str())) found.emplace_back(name, e.is_directory(ec));
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return stricmp(a.first.c_str(), b.first.c_str()) < 0; });
    f->names.insert(f->names.end(), found.begin(), found.end());
    if (f->names.empty()) {
        delete f;
        return reinterpret_cast<void*>(-1);
    }
    fill(*f, f->next++, d);
    return f;
}
int find_next(void* h, FindData* d) {
    auto* f = static_cast<Find*>(h);
    if (f->next >= f->names.size()) return 0;
    fill(*f, f->next++, d);
    return 1;
}
int find_close(void* h) {
    delete static_cast<Find*>(h);
    return 1;
}
void output_debug_string(const char* s) {
    if (std::getenv("PUX_LOG")) std::fputs(s, stderr);
}
}  // namespace pux::pue1::game::crt
#endif
