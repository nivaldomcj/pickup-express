// The crash log's shared parts: the log lines' ring, the noted reason, the
// symbol table and the report's text (crash.h).
#include "crash/crash.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>
#if !defined(__EMSCRIPTEN__)
#include <cxxabi.h>
#endif

#include "crash/crash_impl.h"

namespace pux::crash {
namespace detail {

Out g_out;
char g_header[1024];
char g_folder[1024];
After g_after = nullptr;

namespace {
constexpr int kLines = 64, kLineSize = 256;
char g_lines[kLines][kLineSize];
std::atomic<unsigned> g_next{0};  // lines written so far
char g_note[512];

std::vector<Symbol> g_symbols;
std::string g_names;
}  // namespace

void Out::s(const char* t) { s(t, std::strlen(t)); }
void Out::s(const char* t, size_t len) {
    len = std::min(len, kSize - 1 - n);
    std::memcpy(buf + n, t, len);
    n += len;
}
void Out::ch(char c) {
    if (n < kSize - 1) buf[n++] = c;
}
void Out::hex(uint64_t v, int digits) {
    char t[20];
    int k = 0;
    do t[k++] = "0123456789abcdef"[v & 15], v >>= 4;
    while (v);
    while (k < digits) t[k++] = '0';
    s("0x");
    while (k) ch(t[--k]);
}
void Out::dec(uint64_t v, int digits) {
    char t[24];
    int k = 0;
    do t[k++] = char('0' + v % 10), v /= 10;
    while (v);
    while (k < digits) t[k++] = '0';
    while (k) ch(t[--k]);
}

void add_symbol(uintptr_t addr, uintptr_t size, const char* name) {
    if (!addr || !name || !*name) return;
#if defined(__APPLE__)
    if (name[0] == '_') ++name;  // Mach-O's names carry a leading underscore
#endif
    std::string text = name;
#if !defined(__EMSCRIPTEN__)
    int status = 1;
    const char* m = name;
    if (m[0] == '_' && m[1] == 'Z') {
        if (char* d = abi::__cxa_demangle(m, nullptr, nullptr, &status)) {
            if (status == 0) text = d;
            std::free(d);
        }
    }
#endif
    g_symbols.push_back({addr, size, uint32_t(g_names.size())});
    g_names += text;
    g_names += '\0';
}

void sort_symbols() {
    std::sort(g_symbols.begin(), g_symbols.end(), [](const Symbol& a, const Symbol& b) { return a.addr < b.addr; });
    // A symbol without a size reaches up to the next one (at most 1 MB).
    for (size_t i = 0; i < g_symbols.size(); ++i)
        if (!g_symbols[i].size) {
            const uintptr_t next = i + 1 < g_symbols.size() ? g_symbols[i + 1].addr : g_symbols[i].addr + 1;
            g_symbols[i].size = std::min<uintptr_t>(next - g_symbols[i].addr, uintptr_t(1) << 20);
        }
}

bool find_symbol(uintptr_t pc, const char** name, uintptr_t* offset) {
    // The last symbol at or below pc (no allocation).
    size_t lo = 0, hi = g_symbols.size();
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (g_symbols[mid].addr <= pc) lo = mid + 1;
        else hi = mid;
    }
    if (!lo) return false;
    const Symbol& s = g_symbols[lo - 1];
    if (pc - s.addr >= s.size) return false;
    *name = g_names.c_str() + s.name;
    *offset = pc - s.addr;
    return true;
}
size_t symbol_count() { return g_symbols.size(); }

void file_name(char* name) {
    // The date from the clock's seconds, by hand (gmtime is not for signal handlers).
    const int64_t t = int64_t(std::time(nullptr));
    int64_t days = t / 86400, secs = t % 86400;
    if (secs < 0) secs += 86400, --days;
    // civil_from_days (Howard Hinnant's algorithm)
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const int64_t doe = days - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;
    const int64_t y = yoe + era * 400 + (m <= 2);
    char* p = name;
    auto put = [&p](const char* t) {
        while (*t) *p++ = *t++;
    };
    auto num = [&p](int64_t v, int width) {
        for (int i = width - 1; i >= 0; --i, v /= 10) p[i] = char('0' + v % 10);
        p += width;
    };
    put("crash-");
    num(y, 4), num(m, 2), num(d, 2);
    put("-");
    num(secs / 3600, 2), num(secs / 60 % 60, 2), num(secs % 60, 2);
    put(".log");
    *p = 0;
}

void write_tail(Out& o) {
    if (g_note[0]) {
        o.s("\nreason: ");
        o.s(g_note);
        o.ch('\n');
    }
    const unsigned next = g_next.load();
    const unsigned first = next > kLines ? next - kLines : 0;
    o.s("\nthe game's last log lines (");
    o.dec(next - first);
    o.s(" of ");
    o.dec(next);
    o.s("):\n");
    for (unsigned i = first; i < next; ++i) {
        o.s("  ");
        o.s(g_lines[i % kLines], strnlen(g_lines[i % kLines], kLineSize));
        o.ch('\n');
    }
}

void write_frame(Out& o, int i, uintptr_t pc, const char* module, uintptr_t module_base) {
    o.s("  #");
    o.dec(uint64_t(i), 2);
    o.ch(' ');
    o.hex(pc, 2 * int(sizeof(void*)));
    // A return address is just past its call, which may be the function's
    // last instruction (a call that never returns): its function is pc - 1's.
    const char* name;
    uintptr_t off;
    if (find_symbol(i ? pc - 1 : pc, &name, &off)) {
        o.ch(' ');
        o.s(name);
        o.s(" + ");
        o.hex(off + (i ? 1 : 0));
    }
    if (module) {
        // The file's name only: a path could name the player.
        const char* base = module;
        for (const char* p = module; *p; ++p)
            if (*p == '/' || *p == '\\') base = p + 1;
        o.s(" (");
        o.s(base);
        o.s(" + ");
        o.hex(pc - module_base);
        o.ch(')');
    }
    o.ch('\n');
}

}  // namespace detail

void line(const char* text) {
    const unsigned i = detail::g_next.load() % detail::kLines;
    std::snprintf(detail::g_lines[i], detail::kLineSize, "%s", text);
    detail::g_next.fetch_add(1);
}

void note(const char* text) { std::snprintf(detail::g_note, sizeof detail::g_note, "%s", text); }

const char* folder() { return detail::g_folder; }

void install(const char* folder, const char* header, After after) {
    using namespace detail;
    std::snprintf(g_header, sizeof g_header, "%s", header);
    // The folder is made by the handler, when there is a report: the parent
    // folders now (the settings folder, which the game makes anyway).
    std::string f = folder && *folder ? folder : ".";
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(std::u8string(f.begin(), f.end())).parent_path(), ec);
#if defined(_WIN32)
    for (char& c : f)
        if (c == '/') c = '\\';  // the path the message shows, as Windows writes it
    if (f.back() != '\\') f += '\\';
#else
    if (f.back() != '/') f += '/';
#endif
    std::snprintf(g_folder, sizeof g_folder, "%s", f.c_str());
    g_after = after;
#if !defined(__EMSCRIPTEN__)
    install_system();
#endif
}

}  // namespace pux::crash
