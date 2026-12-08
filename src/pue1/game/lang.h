// The language file of Pickup.exe (0x411ac0-0x411e10; docs/game/pickup-exe.md,
// "Language file & strings"), ported from the assembly.
//
// The string table (8 bytes): +0x0 the first entry, +0x4 a copy of a name
// (the constructor's argument). An entry (0x14): +0x0 next, +0x4 prev, +0x8
// the table (its head word), +0xc the string id, +0x10 the text (_strdup'ed,
// freed with free). The .lang file has lines "KEY = text"; the keys are the
// exe's table at 0x440558 (PUE1: 0x7c pairs {id, name}, read from the exe;
// PT-BR's 0x83 at 0x441558).
#pragma once
// String ids in src/pue1 are PUE1's (tools/re/pue1_lang_ids.py --write, 10.4.5).

#include "game/crt.h"
#include "game/exe.h"

namespace pux::pue1::game {

namespace lang_detail {
// Unlinks an entry from its table: next's prev, then prev's next or the
// table's head.
inline void unlink(u8* e) {
    if (u8* n = ptr<u8>(e, 0x0)) at<u32>(n, 0x4) = at<u32>(e, 0x4);
    if (u8* p = ptr<u8>(e, 0x4))
        at<u32>(p, 0x0) = at<u32>(e, 0x0);
    else
        at<u32>(ptr<u8>(e, 0x8), 0x0) = at<u32>(e, 0x0);
}
inline bool blank(char c) { return c == ' ' || c == '\t'; }
// The original's inlined strlen (repne scasb).
inline u32 slen(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    return n;
}
}  // namespace lang_detail

// 0x411ac0 (table, name): no entries; +0x4 = a copy of name (or 0).
inline void* lang_init_0x411ac0(void* t, const char* name) {
    if (name) {
        set_ptr(t, 0x4, crt::strdup(name));
        at<u32>(t, 0x0) = 0;
        return t;
    }
    at<u32>(t, 0x4) = 0;
    at<u32>(t, 0x0) = 0;
    return t;
}

// 0x411b00: frees every entry (its text with free, the entry with operator
// delete) and the name.
inline void lang_free_0x411b00(void* t) {
    while (u8* e = ptr<u8>(t, 0x0)) {
        lang_detail::unlink(e);
        if (char* s = ptr<char>(e, 0x10)) crt::free(s);
        ::operator delete(e);
    }
    if (char* s = ptr<char>(t, 0x4)) crt::free(s);
}

// 0x411e10 (entry, table, id, text): the entry for id with a copy of text in
// which "\n"/"\N" become a newline, "\0".."\7" that byte value (PUE1 has no
// "\t"/"\T" escape, PT-BR's tab; 10.4.5); any other "\x" stays as is (both
// bytes, so a "\" at the end copies the terminator and the scan goes on past
// it, as the original's). Then put
// first in the table. A null text is read through (0), as the original.
inline void* lang_entry_0x411e10(void* e, void* table, u32 id, const char* text) {
    set_ptr(e, 0x8, table);
    at<u32>(e, 0xc) = id;
    char* const dup = text ? crt::strdup(text) : nullptr;
    set_ptr(e, 0x10, dup);
    char *d = dup, *s = dup;
    for (char c; (c = *s) != 0;) {
        if (c == '\\') {
            const char n = s[1];
            if (n == 'n' || n == 'N') {
                *d++ = '\n', s += 2;
            } else if (static_cast<signed char>(n) >= '0' && static_cast<signed char>(n) <= '7') {
                *d++ = char(n - '0'), s += 2;
            } else {
                d[0] = '\\', d[1] = n;
                d += 2, s += 2;
            }
            continue;
        }
        if (s != d) *d = c;
        ++d, ++s;
    }
    if (s != d) *d = 0;
    at<u32>(e, 0x0) = at<u32>(table, 0x0);
    if (u8* n = ptr<u8>(e, 0x0)) set_ptr(n, 0x4, e);
    set_ptr(table, 0x0, e);
    at<u32>(e, 0x4) = 0;
    return e;
}

// 0x411b70 (table, path): loads a .lang file (fopen "rt", 0x4413bc). Each line
// (fgets, 0xffe bytes into a zeroed 0x1000-byte buffer after a 0 byte, the
// sentinel of the backward trims): end of line (\n, \r) trimmed; split at the
// first '='; the text without leading and trailing blanks (space, tab), the
// key the same; a line with an empty part is skipped. The key is looked up
// (_stricmp) among the exe's 0x7c key names (0x440558; PT-BR 0x83 at 0x441558); a known key replaces
// any entry of its id (freed) with a new one (new 0x14, 0x411e10). False if
// the file does not open.
inline bool lang_load_0x411b70(void* t, const char* path) {
    crt::File* f = crt::fopen(path, exe::str(0x4413bc));
    if (!f) return false;
    char buf[0x1000];
    buf[0] = exe::ref<char>(0x44264c);  // ""
    for (unsigned i = 1; i < sizeof buf; ++i) buf[i] = 0;
    char* const line = buf + 1;
    while (crt::fgets(line, 0xffe, f)) {
        using lang_detail::blank;
        if (lang_detail::slen(line) < 1) continue;
        for (char* p = line + lang_detail::slen(line) - 1; *p == '\n' || *p == '\r'; --p) *p = 0;
        if (lang_detail::slen(line) < 1) continue;
        char* key = line;
        char* val = crt::strchr(line, '=');
        if (!val) continue;
        *val = 0;
        do ++val;
        while (blank(*val));
        if (lang_detail::slen(val) < 1) continue;
        for (char* p = val + lang_detail::slen(val) - 1; blank(*p); --p) *p = 0;
        if (lang_detail::slen(val) < 1) continue;
        while (blank(*key)) ++key;
        if (lang_detail::slen(key) < 1) continue;
        for (char* p = key + lang_detail::slen(key) - 1; blank(*p); --p) *p = 0;
        if (lang_detail::slen(key) < 1) continue;
        int32_t i = 0;
        for (; i < 0x7c; ++i)  // PUE1: 0x7c keys at 0x440558 (PT-BR 0x83 at 0x441558)
            if (crt::stricmp(exe::deref<char>(0x44055c + 8 * u32(i)), key) == 0) break;
        if (i >= 0x7c) continue;
        const u32 id = exe::ref<u32>(0x440558 + 8 * u32(i));
        u8* e = ptr<u8>(t, 0x0);
        while (e && at<u32>(e, 0xc) != id) e = ptr<u8>(e, 0x0);
        if (e) {
            lang_detail::unlink(e);
            if (char* s = ptr<char>(e, 0x10)) crt::free(s);
            ::operator delete(e);
        }
        if (void* n = ::operator new(0x14)) lang_entry_0x411e10(n, t, id, val);
    }
    crt::fclose(f);
    return true;
}

// 0x411de0 (table, id): the text of string id, or "*Error*" (0x4413c0).
inline char* lang_get_0x411de0(void* t, u32 id) {
    for (u8* e = ptr<u8>(t, 0x0); e; e = ptr<u8>(e, 0x0))
        if (at<u32>(e, 0xc) == id) return ptr<char>(e, 0x10);
    return exe::ptr<char>(0x4413c0);
}

}  // namespace pux::pue1::game
