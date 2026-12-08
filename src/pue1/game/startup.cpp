// The game's start-up, window and shutdown (startup.h), ported from the
// assembly: 0x411ec0-0x412489, 0x412840-0x413472, 0x4134f0-0x414083,
// 0x413fa0-0x4147d9, 0x414630-0x414953, 0x423ec0-0x4249cc, 0x42b950-0x42cd88.
#include "game/startup.h"

#include "cc/camera.h"
#include "cc/gtdevice.h"
#include "cc/gtimage.h"
#include "cc/gttexture.h"
#include "game/settings.h"
#include "game/game.h"
#include "game/input.h"
#include "game/content.h"
#include "game/menu.h"

namespace pux::pue1::game {

// ---- the Game's vtables --------------------------------------------------------------
#ifndef PUX_SUBST
namespace startup_vt {
// +0: slot 0 the menu action (0x420010); +4: the CcCallback base, slot 0 the
// loading progress (0x41fea0). (Cc's own calls through the +4 base expect a
// C++ CcCallback there, whose vtable pointer is 8 bytes natively: see
// town.h's scene load.)
void* const kGame[1] = {slot(&menu_action_0x420010<pux::cc::Real>)};
void* const kGameCallback[1] = {slot(&loading_progress_0x41fea0<pux::cc::Real>)};
}  // namespace startup_vt
#endif

namespace startup_detail {
using X = pux::cc::Real;
// A constant list of words to loop over (no std::initializer_list in the
// freestanding 32-bit build).
template <u32... V>
struct Words {
    static constexpr u32 v[] = {V...};
};
using namespace startup;

inline Game* global_game() { return pux::cc::ptr_from_bits<Game>(exe::ref<u32>(kGlobalGame)); }
inline void set_global_game(Game* g) { exe::ref<u32>(kGlobalGame) = g ? pux::cc::ptr_bits(g) : 0u; }
// The word of a table of char* in the exe's data (the help and credit lines).
inline u32& line_word(u32 table, u32 i) { return exe::ref<u32>(table + 4 * i); }
inline void* wnd_of(Game* g) { return ptr<void>(g, 0x2c); }
inline GtDevice* device(Game* g) { return ptr<GtDevice>(g, 0x12d8); }
inline void* settings(Game* g) { return ptr<void>(g, 0x78); }
inline char* text(Game* g, u32 id) { return lang_get_0x411de0(ptr<void>(g, 0x12b8), id); }

// The final vtables (+0 0x43c8a4, +4 0x43c8a0).
inline void set_game_vtables(Game* g) {
#ifdef PUX_SUBST
    at<u32>(g, 0x0) = 0x43c8a4;
    at<u32>(g, 0x4) = 0x43c8a0;
#else
    set_vtable(g, startup_vt::kGame);
    at<u32>(g, 0x4) = pux::cc::ptr_bits(const_cast<void**>(startup_vt::kGameCallback));
#endif
}

// The package types not taken (+0x11 clear) in the game's list +0x1250.
inline int32_t free_package_types(Game* g) {
    int32_t n = 0;
    for (u8* p = leaf_detail::step(g, 0x1244, nullptr, 0x4); p; p = leaf_detail::step(g, 0x1244, p, 0x4))
        if (!at<u8>(p, 0x11)) ++n;
    return n;
}

// A Cc object the game holds at `off` destroyed and freed, the field cleared
// (the shutdown's sequences).
template <class T>
inline void free_cc(Game* g, unsigned off) {
    if (T* p = ptr<T>(g, off)) cc_delete(p);
    at<u32>(g, off) = 0;
}
// A game object at `off` deleted through its vtable (slot 0, flag 1).
inline void vdelete(Game* g, unsigned off) {
    if (void* p = ptr<void>(g, off)) vcall<void*>(p, 0, 1u);
    at<u32>(g, off) = 0;
}

// The typed text ends with the password at `code` (_strnicmp of its length
// before +0x2c9).
inline bool typed(Game* g, u32 code) {
    const char* s = exe::str(code);
    const u32 n = crt::strlen(s);
    return crt::strnicmp(&at<char>(g, 0x2c9) - n, s, n) == 0;
}
inline void message(Game* g, u32 str) { crt::strcpy(&at<char>(g, 0x2c9), exe::str(str)); }
}  // namespace startup_detail
using namespace startup_detail;

// ---- 0x411ec0: the constructor -------------------------------------------------------
Game* game_ctor_0x411ec0(Game* g, void* instance, void* wnd, const char* cmdline) {
#ifdef PUX_SUBST
    at<u32>(g, 0x0) = 0x43c8a8;                 // the +0 base's vtable while constructing
    at<u32>(g, 0x4) = exe::ref<u32>(0x43c200);  // CcCallback's vftable (Cc.dll's, from its import slot)
#endif
    at<u32>(g, 0x284) = 1;
    at<u32>(g, 0x288) = 1;
    at<u8>(g, 0x38) = 1;
    set_ptr(g, 0x28, instance);
    at<u32>(g, 0x4c) = 0x3f800000;  // 1.0
    at<u32>(g, 0x50) = 0x3f800000;
    set_game_vtables(g);
    set_ptr(g, 0x2c, wnd);
    at<u32>(g, 0x3c) = 0x280;
    at<u32>(g, 0x40) = 0x1e0;
    at<u32>(g, 0x44) = 0x44200000;  // 640.0
    at<u32>(g, 0x48) = 0x43f00000;  // 480.0
    for (unsigned off : Words<0x28cu, 0x290u, 0x294u, 0x298u, 0x29cu, 0x2a0u, 0x2a4u, 0x30u, 0x34u, 0x60u>::v) at<u32>(g, off) = 0;
    // PUE1 (0x411f7b): the screen mode in the game, 1 at 640 x 480 (PT-BR: the settings' +0x24)
    at<u32>(g, 0x54) = 1;
    at<u32>(g, 0x58) = 0x280;
    at<u32>(g, 0x5c) = 0x1e0;
    for (unsigned off : Words<0x2a8u, 0x25u, 0x26u, 0x27u>::v) at<u8>(g, off) = 0;
    crt::memset(&at<u8>(g, 0x2a9), 0, 0x20);  // the typed characters (rep stosd)
    at<u8>(g, 0x309) = 0;
    at<u8>(g, 0x30a) = 0;
    crt::memset(&at<u8>(g, 0x30c), 0, 0x400);
    for (unsigned i = 0; i < 0x20; ++i) {  // 32 entries of 0x4c from +0x70c
        const unsigned e = 0x70c + 0x4c * i;
        at<u32>(g, e) = 0xffffffffu;
        crt::strcpy(&at<char>(g, e + 0x4), exe::str(0x44264c));  // ""
        crt::strcpy(&at<char>(g, e + 0xc), exe::str(0x44264c));
    }
    at<u8>(g, 0x10ac) = 1;
    for (unsigned off : Words<0x10b0u, 0x10b4u, 0x10b8u, 0x10bcu, 0x6cu, 0x68u, 0x70u, 0x78u>::v) at<u32>(g, off) = 0;
    at<u8>(g, 0x74) = 0;  // PUE1's input type byte (0x412043); +0x78 the settings
    at<u32>(g, 0x1298) = 2;
    for (unsigned off : Words<0x129cu, 0x129du, 0x129eu>::v) at<u8>(g, off) = 0;
    at<u32>(g, 0x12a0) = 0x420c0000;  // 35.0
    for (unsigned off : Words<0x12b0u, 0x12b1u, 0x12b2u, 0x12b3u>::v) at<u8>(g, off) = 0;
    for (unsigned off = 0x117c; off <= 0x121c; off += 4) at<u32>(g, off) = 0;
    for (unsigned off : Words<0x1224u, 0x1228u, 0x122cu, 0x1230u, 0x1234u, 0x123cu, 0x1240u, 0x1244u, 0x1248u, 0x1238u, 0x1268u>::v)
        at<u32>(g, off) = 0;
    at<u32>(g, 0x125c) = 0xffffffffu;
    for (unsigned off : Words<0x126cu, 0x1270u, 0x1274u, 0x1278u, 0x12b8u, 0x12bcu, 0x12c0u, 0x12c4u>::v) at<u32>(g, off) = 0;
    at<u32>(g, 0x12c8) = 1;
    at<u32>(g, 0x12cc) = 3;
    for (unsigned off : Words<0x12d0u, 0x12d4u, 0x12d8u, 0x12dcu, 0x12e0u>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x12e4; off <= 0x12e8; ++off) at<u8>(g, off) = 0;  // PUE1: five debug flags (no location)
    crt::memset(&at<u8>(g, 0x12ec), 0, 0x320);
    at<u8>(g, 0x160c) = 0;
    at<u8>(g, 0x160d) = 1;
    at<u8>(g, 0x160e) = 0;
    for (unsigned off = 0x1618; off <= 0x1630; off += 8) at<i64>(g, off) = -100000;  // -1 s
    for (unsigned off = 0x160f; off <= 0x1612; ++off) at<u8>(g, off) = 1;
    for (unsigned off : Words<0x163cu, 0x1640u, 0x1644u, 0x1638u, 0x1648u>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x94; off <= 0xd0; off += 4) at<u32>(g, off) = 0;
    for (unsigned off : Words<0x8u, 0xcu, 0x10u, 0x14u>::v) at<u32>(g, off) = 0;
    at<u8>(g, 0x18) = 0;
    at<u32>(g, 0x1c) = 0;
    for (unsigned off : Words<0x20u, 0x21u, 0x22u>::v) at<u8>(g, off) = 0;
    for (unsigned off = 0x164c; off <= 0x1680; off += 4) at<u32>(g, off) = 0;
    for (unsigned off = 0x10c0; off <= 0x1104; off += 4) at<u32>(g, off) = 0;
    at<u32>(g, 0x1124) = 0;
    at<u32>(g, 0x1128) = 0;
    at<u8>(g, 0x112c) = 0;
    for (unsigned off : Words<0x1130u, 0x1138u, 0x113cu>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x1108; off <= 0x111c; off += 4) at<u32>(g, off) = 0;
    for (unsigned off = 0x1140; off <= 0x1154; off += 4) at<u32>(g, off) = 0;
    at<u32>(g, 0x116c) = 1;
    at<u32>(g, 0x1174) = 1;
    at<u32>(g, 0x1170) = 2;
    at<u32>(g, 0x1178) = 3;
    for (unsigned off : Words<0x127cu, 0x1280u, 0x1284u, 0x1288u, 0x1290u, 0x1294u>::v) at<u32>(g, off) = 0;

    // The command line: "-name value" pairs (values up to a space).
    // (The original leaves `value` as its stack until the first '-'.)
    char key[0x100] = {}, value[0x100] = {};
    const char* s = cmdline;
    const char* key_start = nullptr;
    for (;;) {
        const char* value_start = nullptr;
        for (;;) {
            char ch = *s;
            if (value_start) {
                if (ch == ' ' || ch == 0) {
                    crt::strncpy(value, value_start, unsigned(s - value_start));
                    ch = *s;
                    value_start = nullptr;
                    if (ch == 0) continue;
                }
                ++s;
                continue;
            }
            if (key_start) {
                if (ch == ' ' || ch == 0) {
                    crt::strncpy(key, key_start, unsigned(s - key_start));
                    ch = *s;
                    key_start = nullptr;
                    if (ch == 0) continue;
                }
                ++s;
                continue;
            }
            if (ch == ' ') {
                ++s;
                continue;
            }
            if (ch != 0 && ch != '-') {
                value_start = s;
                continue;
            }
            break;
        }
        if (crt::strlen(key)) {
            if (!crt::strcmp(key, exe::str(0x441644)) && crt::strlen(value)) {  // "driver"
                if (char* p = ptr<char>(g, 0x30)) crt::free(p);
                set_ptr(g, 0x30, crt::strdup(value));
            } else if (!crt::strcmp(key, exe::str(0x441638)) && crt::strlen(value)) {  // "language"
                if (char* p = ptr<char>(g, 0x34)) crt::free(p);
                set_ptr(g, 0x34, crt::strdup(value));
            } else if (!crt::strcmp(key, exe::str(0x441638))) {  // "fullscreen"
                at<u8>(g, 0x38) = 1;
            } else if (!crt::strcmp(key, exe::str(0x441620))) {  // "windowed"
                at<u8>(g, 0x38) = 0;
            } else if (!crt::strcmp(key, exe::str(0x441614))) {  // "stdkeyboard"
                at<u8>(g, 0x22) = 1;
            } else if (!crt::strcmp(key, exe::str(0x44160c))) {  // "cdrun"
                at<u8>(g, 0x20) = 1;
            } else if (!crt::strcmp(key, exe::str(0x4415fc))) {  // "disablemusic"
                at<u8>(g, 0x21) = 1;
            }
        }
        if (!*s) break;
        crt::memset(key, 0, sizeof key);
        crt::memset(value, 0, sizeof value);
        key_start = ++s;
    }
    at<u8>(g, 0x23) = 1;
    at<u8>(g, 0x24) = 0;
    return g;
}

// ---- 0x412800: the destructor --------------------------------------------------------
void game_dtor_0x412800(Game* g) {
    set_game_vtables(g);
    game_shutdown_0x4134f0(g);
    if (char* p = ptr<char>(g, 0x34)) crt::free(p);
    if (char* p = ptr<char>(g, 0x30)) crt::free(p);
}

// ---- 0x412840: init ------------------------------------------------------------------
namespace startup_detail {
// Menu\Help.txt read whole and cut into lines that fit the screen width less
// 160 pixels in font +0x164c, at 0x442654 (count +0x60).
void load_help(Game* g) {
    crt::File* f = crt::fopen(exe::str(0x442748), exe::str(0x4413bc));  // "Menu\Help.txt", "rt"
    crtx::fseek(f, 0, 2);
    const int32_t size = crtx::ftell(f);
    crtx::fseek(f, 0, 0);
    char* all = static_cast<char*>(::operator new(u32(size + 1)));
    all[0] = 0;
    static char line[0x1388];
    if (crt::fgets(line, 0x1388, f)) {
        do crt::strcat(all, line);
        while (crt::fgets(line, 0x1388, f));
    }
    crt::fclose(f);
    static char word[0x3e8], cur[0x2700];
    u32 pos = 0;
    cur[0] = 0;
    word[0] = 0;
    at<u32>(g, 0x60) = 0;
    if (all[0]) {
        for (;;) {
            // A line starts with the word that did not fit (not a space or a newline).
            cur[0] = 0;
            if (word[0] != ' ' && word[0] != '\n') crt::strcat(cur, word);
            for (;;) {
                char ch = all[pos];
                if (ch == '\n') {
                    ++pos;
                    word[0] = ch;
                    word[1] = 0;
                    break;
                }
                if (ch == 0) break;
                unsigned i = 0;
                if (ch == ' ') {
                    do {
                        ++pos;
                        word[i] = ch;
                        word[i + 1] = 0;
                        ++i;
                    } while (all[pos] == ' ');
                } else {
                    while (ch != '\n' && ch != 0) {
                        ++pos;
                        word[i] = ch;
                        word[i + 1] = 0;
                        ++i;
                        ch = all[pos];
                        if (ch == ' ') break;
                    }
                }
                GtFont* font = ptr<GtFont>(g, 0x163c);
                const float ww = F(X(gtfont_string_width(font, word)));  // stored (fstp dword)
                const X wl = X(gtfont_string_width(font, cur)) + X(ww);
                const X limit = X(device(g)->screen_w) - X(160.0f);  // 0x43d8d0
                if (limit < wl) break;  // fcompp; test ah, 5; jnp
                crt::strcat(cur, word);
            }
            const u32 n = at<u32>(g, 0x60);
            char* p = static_cast<char*>(::operator new(crt::strlen(cur) + 1));
            line_word(kHelpLines, n) = p ? pux::cc::ptr_bits(p) : 0u;
            crt::strcpy(p, cur);
            at<u32>(g, 0x60) = n + 1;
            if (!all[pos]) break;
        }
    }
    ::operator delete(all);
}
// UI string 0x75 cut at its newlines into 0x442654 (255 lines at most, then a 0).
void load_credits(Game* g) {
    const char* start = text(g, 0x73);
    int32_t i = 0;
    for (;;) {
        const char* e = start;
        while (*e != '\n' && *e) ++e;
        const u32 len = u32(e - start);
        char* p = static_cast<char*>(::operator new(len + 1));
        line_word(kCreditLines, u32(i)) = p ? pux::cc::ptr_bits(p) : 0u;
        crt::memset(p, 0, len + 1);
        crt::strncpy(p, start, len);
        ++i;
        if (!*e || i >= 0xff) break;
        start = e + 1;
    }
    line_word(kCreditLines, u32(i)) = 0;
}
}  // namespace startup_detail

bool game_init_0x412840(Game* g) {
    game_shutdown_0x4134f0(g);
    at<u8>(g, 0x23) = 1;
    // The settings file in the user's Local Settings\Application Data
    // (SHGetFolderPathA, CSIDL_LOCAL_APPDATA), else C:\.
    char path[0x104] = {};  // (left as the stack when SHGetFolderPathA fails, in the original)
    void* lib = sys::load_library(exe::str(0x44298c));  // "shfolder.dll"
    sys::FolderPathFn folder = nullptr;
    if (lib && (folder = reinterpret_cast<sys::FolderPathFn>(sys::get_proc_address(lib, exe::str(0x442978)))))  // "SHGetFolderPathA"
        folder(nullptr, 0x1c, nullptr, 0, path);
    else
        crt::sprintf(path, exe::str(0x442974));  // "C:\"
    if (lib) sys::free_library(lib);
    const u32 n = crt::strlen(path);
    const char last = n ? path[n - 1] : 0;  // (the original reads the byte before an empty path)
    crt::strcat(path, last == '\\' ? exe::str(0x44294c) : exe::str(0x442960));  // "PickupExpress.cfg", "\PickupExpress.cfg"
    void* cp = ::operator new(cfg::kSize);
    set_ptr(g, 0x78, cp ? config_ctor_0x40e410(cp, g, path) : nullptr);
    if (!config_load_0x40e570(settings(g))) {
        // The locked items of a first run.
        for (u32 item : Words<0x442934u, 0x44291cu, 0x442908u, 0x4428f4u, 0x4428d8u, 0x4428c0u, 0x4428a8u, 0x442894u, 0x442880u, 0x44286cu, 0x44285cu, 0x442848u>::v)
            config_lockf(settings(g), exe::str(item));
    }
    // The renderer: -driver or gtSoftware, + ".dll".
    char buf[0x100];
    const char* drv = ptr<char>(g, 0x30);
    crt::strcpy(buf, drv && crt::strlen(drv) >= 1 ? drv : exe::str(0x44283c));  // "gtSoftware"
    crt::strcat(buf, exe::str(0x441724));                                     // ".dll"
    set_ptr(g, 0x12d8, GtOpenDevice(buf, ptr<HWND__>(g, 0x2c)));
    if (!device(g)) return false;
    if (!device(g)->Init()) {
        game_shutdown_0x4134f0(g);
        return false;
    }
    if (!game_set_mode_0x41b7f0(g, 0x280, 0x1e0)) return false;
    GtTextureGroup* tg = cc_new<GtTextureGroup>(device(g));
    set_ptr(g, 0x117c, tg);
    tg->AddSearchPath(xstr(0x44171c));                               // "Menu"
    ptr<GtTextureGroup>(g, 0x117c)->AddSearchPath(xstr(0x440100));  // "."
    at<u8>(g, 0x24) = 1;
    // The language: -language or portuguese, its first letter capitalised, + ".lang".
    const char* language = ptr<char>(g, 0x34);
    crt::strcpy(buf, language ? language : exe::str(0x442820));  // "portuguese"
    buf[0] = static_cast<char>(crtx::toupper(static_cast<int8_t>(buf[0])));
    if (void* t = ptr<void>(g, 0x12b8)) {
        lang_free_0x411b00(t);
        ::operator delete(t);
    }
    void* tp = ::operator new(8);
    void* table = tp ? lang_init_0x411ac0(tp, buf) : nullptr;
    set_ptr(g, 0x12b8, table);
    char file[0x104];
    crt::strcpy(file, buf);
    crt::strcat(file, exe::str(0x441714));  // ".lang"
    lang_load_0x411b70(table, file);
    sys::set_window_text(wnd_of(g), text(g, 0x37));
    // The menu font and the intro image with UI string 0x3a at the bottom right.
    GtFont* font = cc_new<GtFont>(device(g), xstr(0x441704));  // "Fonts"
    set_ptr(g, 0x1644, font);
    font->Load(xstr(0x4416f0));  // "Fonts\font150.fnt"
    {
#ifdef PUX_SUBST
        GtImage intro;
        GtImage* img = &intro;
#else
        GtImage* img = cc_new<GtImage>();  // natively in the arena (the original's is on the stack)
#endif
        if (img->LoadAs(xstr(0x4416e0), device(g)->GetScreenFormat(), false, true)) {  // "Menu\Intro.gti"
            device(g)->WriteScreen(img, 0, 0);
            GtFont* f = ptr<GtFont>(g, 0x1644);
            f->halign = GTFONTALIGN_END;
            f->valign = GTFONTALIGN_END;
            char* s = text(g, 0x38);
            GtDevice* d = device(g);
            const float y = F(X(d->screen_h) - X(10.0f));  // 0x43c544
            const float x = F(X(d->screen_w) - X(10.0f));
            ptr<GtFont>(g, 0x1644)->Print(x, y, s);
            device(g)->Present();
        }
#ifndef PUX_SUBST
        cc_delete(img);
#endif
    }
    // The other fonts.
    const struct {
        unsigned off;
        u32 file;
    } fonts[] = {{0x163c, 0x4416cc}, {0x1638, 0x4416b8}, {0x1640, 0x4416a4}, {0x1648, 0x441690}};  // fontdel, system8, minifont, siffror
    for (const auto& ft : fonts) {
        GtFont* fo = cc_new<GtFont>(device(g), xstr(0x441704));
        set_ptr(g, ft.off, fo);
        fo->Load(xstr(ft.file));
    }
    // The camera: a CcCamera with GameCamera's vtable (PUE1 0x43c8ac; PT-BR 0x43d8d8).
#ifdef PUX_SUBST
    void* camp = ::operator new(0x9e4);
    CcCamera* cam = nullptr;
    if (camp) {
        cam = new (camp, Place{}) CcCamera();
        at<u32>(cam, 0x0) = 0x43c8ac;
    }
#else
    CcCamera* cam = cc_new<GameCamera>();
#endif
    set_ptr(g, 0x12dc, cam);
    {
        GtDevice* d = device(g);
        cam->SetWindow(d->clip_x0, d->clip_y0, d->clip_x1, d->clip_y1);
        const float cy = F((X(d->clip_y1) - X(d->clip_y0)) * X(0.5f) + X(d->clip_y0));  // 0x43c50c
        const float cx = F((X(d->clip_x1) - X(d->clip_x0)) * X(0.5f) + X(d->clip_x0));
        ptr<CcCamera>(g, 0x12dc)->SetCentre(cx, cy);
        ptr<CcCamera>(g, 0x12dc)->SetClippingDist(0.01f, 100.0f);  // 0x3c23d70a, 0x42c80000
        ptr<CcCamera>(g, 0x12dc)->SetMatrixRotation();
        ptr<CcCamera>(g, 0x12dc)->SetFov(70.0f);  // 0x428c0000
        ptr<CcCamera>(g, 0x12dc)->lod = 1;
    }
    // The sound device: 3D, else 2D, else off (the 2D device failing too).
    {
        void* p = ::operator new(0x8c);
        set_ptr(g, 0x12e0, p ? fn_0x40a2f0(p, g) : nullptr);
        u32 msg = 0x44165c;  // "Sound - Using 3D"
        if (!vcall<u8>(ptr<void>(g, 0x12e0), 1, wnd_of(g))) {
            if (void* s = ptr<void>(g, 0x12e0)) {
                fn_0x4086b0(s);
                ::operator delete(s);
            }
            void* q = ::operator new(0x88);
            set_ptr(g, 0x12e0, q ? fn_0x40a0b0(q, g) : nullptr);
            msg = vcall<u8>(ptr<void>(g, 0x12e0), 1, wnd_of(g)) ? 0x44167c : 0x441670;  // "Sound - Using 2D", "Sound - Off"
        }
        sys::log(g, exe::str(msg));
        if (void* s = ptr<void>(g, 0x12e0)) vcall<void>(s, 4, config_get_28_0x40f350(settings(g)));  // the volume
        set_ptr(g, 0x1180, vcall<void*>(ptr<void>(g, 0x12e0), 9));
    }
    // The input devices: mouse, keyboard (window messages with -stdkeyboard,
    // else DirectInput), joystick; the keyboard must start.
    {
        void* m = ::operator new(0x10);
        set_ptr(g, 0x6c, m ? dimouse_ctor_0x410740(m, wnd_of(g)) : nullptr);
        void* k = ::operator new(0x10);
        if (at<u8>(g, 0x22))
            set_ptr(g, 0x68, k ? winkbd_ctor_0x410180(k, wnd_of(g)) : nullptr);
        else
            set_ptr(g, 0x68, k ? dikbd_ctor_0x410420(k, wnd_of(g)) : nullptr);
        void* j = ::operator new(0xa0);
        set_ptr(g, 0x70, j ? dijoy_ctor_0x410ba0(j, wnd_of(g)) : nullptr);
        at<u32>(g, 0x7c) = 0;
        at<u32>(g, 0x80) = 0;
        at<u32>(g, 0x84) = 0;
        for (unsigned off = 0x84; off <= 0x90; ++off) at<u8>(g, off) = 0;
        if (!vcall<u8>(ptr<void>(g, 0x68), 1)) return false;
    }
    // The network links.
    {
        void* p = ::operator new(0xfc);
        set_ptr(g, 0x10b0, p ? fn_0x402ef0(p) : nullptr);  // UdpHost
        p = ::operator new(0x88);
        set_ptr(g, 0x10b4, p ? fn_0x404170(p) : nullptr);  // UdpClient
        p = ::operator new(0xfc);
        set_ptr(g, 0x10b8, p ? fn_0x401220(p) : nullptr);  // IpxHost?
        p = ::operator new(0x90);
        set_ptr(g, 0x10bc, p ? fn_0x401c90(p) : nullptr);  // IpxClient
    }
    // The portraits; one that does not load is freed.
    for (u32 name : Words<0x4414d8u, 0x442760u, 0x4414c8u, 0x442758u, 0x4414d0u, 0x4414b8u, 0x441474u, 0x4414c0u>::v) {
        // Benny, Biker, Johnny, Dakha, Diana, Penny, Spike, Sarah
        void* p = ::operator new(0x20);
        void* o = p ? character_ctor_0x40e240(p, g, exe::str(name)) : nullptr;
        if (!character_load_0x40e370(o) && o) {
            character_dtor_0x40e2d0(o);
            ::operator delete(o);
        }
    }
    // The content: at least one of each.
    if (int32_t(leaf_detail::count(g, 0x123c, 0x0)) < 1) return false;  // characters
    vehicles_scan_0x4242a0(g);
    if (int32_t(leaf_detail::count(g, 0x1240, 0x4)) < 1) return false;
    sponsors_scan_0x424df0(g);
    packages_scan_0x424430(g);
    if (free_package_types(g) < 1) return false;
    towns_scan_0x4240a0(g);
    if (int32_t(leaf_detail::count(g, 0x1238, 0x110)) < 1) return false;
    menus_build_0x424850(g);
    menu_graphics_0x426a00(g);
    general_sounds_0x4270e0(g);
    set_ptr(g, 0x1268, ::operator new(u32(free_package_types(g)) << 2));
    load_help(g);
    load_credits(g);
    // CD audio, its mixer volume unless -disablemusic, the first track.
    fn_0x4244e0(g);
    const float cd_volume = config_get_2c_0x40f370(settings(g));
    if (!at<u8>(g, 0x21)) {
        u32 value = u32(static_cast<int32_t>(static_cast<i64>(X(cd_volume) * X(65535.0f))));  // 0x43c978, _ftol
        sys::MixerDetails d = {0x18, at<u32>(g, 0x1c), 1, 0, 4, &value};
        sys::mixer_set_details(0, &d, 0);
    }
    fn_0x424670(g, 2);
    clock_reset(g);
    sys::set_window_text(wnd_of(g), text(g, 0));
    at<u8>(g, 0x160e) = 1;
    return true;
}

// ---- 0x4134f0: shutdown --------------------------------------------------------------
void game_shutdown_0x4134f0(Game* g) {
    // The CD volume read back from the mixer (0 with -disablemusic or when
    // the mixer fails).
    if (settings(g)) {
        float v = 0.0f;
        if (!at<u8>(g, 0x21)) {
            u32 value = 0;
            sys::MixerDetails d = {0x18, at<u32>(g, 0x1c), 1, 0, 4, &value};
            if (sys::mixer_get_details(0, &d, 0) == 0)
                v = F(X(static_cast<i64>(value)) * X(__builtin_bit_cast(float, 0x37800080u)));  // 1/65535 (0x43c954)
        }
        config_set_2c_0x40f380(settings(g), v);
    }
    if (!at<u8>(g, 0x21)) {
        if (const u32 id = at<u32>(g, 0x8)) {
            u32 params[4];  // MCI_GENERIC_PARMS, not filled (as the original's stack)
            sys::mci_send_command(id, 0x808, 0, params);  // MCI_STOP
            at<u32>(g, 0xc) = 0;
            at<u8>(g, 0x18) = 0;
        }
        if (at<u32>(g, 0x8)) sys::mci_send_command(0xffffffffu, 0x804, 2, nullptr);  // MCI_ALL_DEVICE_ID, MCI_CLOSE, MCI_WAIT
        at<u32>(g, 0x8) = 0;
        at<u32>(g, 0x1c) = 0;
    }
    if (void* town = ptr<void>(g, 0x12bc)) {
        obj_0x42cb90(town);
        at<u32>(g, 0x12bc) = 0;
    }
    while (void* p = ptr<void>(g, 0x1228)) vcall<void*>(p, 0, 1u);  // the players
    if (settings(g))
        if (u8* s = ptr<u8>(g, 0x12e0)) config_set_28_0x40f360(settings(g), at<float>(s, 0xc));  // the effects volume
    if (settings(g) && at<u8>(g, 0x160e) && int32_t(leaf_detail::count(g, 0x123c, 0x0)) > 1) config_save_0x40e9e0(settings(g));
    ::operator delete(ptr<void>(g, 0x1268));
    at<u32>(g, 0x1268) = 0;
    // The help and credit lines (the tables are not cleared).
    for (u32 i = 0; line_word(kHelpLines, i); ++i) ::operator delete(pux::cc::ptr_from_bits<void>(line_word(kHelpLines, i)));
    for (u32 i = 0; line_word(kCreditLines, i); ++i) ::operator delete(pux::cc::ptr_from_bits<void>(line_word(kCreditLines, i)));
    for (unsigned list : Words<0x1238u, 0x1224u, 0x1240u, 0x1244u>::v)  // towns, tasks, vehicle types, package types
        while (void* p = ptr<void>(g, list)) vcall<void*>(p, 0, 1u);
    while (void* p = ptr<void>(g, 0x1248)) {
        sponsor_dtor_0x42c730(p);
        ::operator delete(p);
    }
    for (unsigned off : Words<0x10bcu, 0x10b8u, 0x10b4u, 0x10b0u>::v) {  // the network links (slot 3: delete)
        if (void* p = ptr<void>(g, off)) vcall<void*>(p, 3, 1u);
        at<u32>(g, off) = 0;
    }
    for (unsigned off : Words<0x1680u, 0x167cu, 0x1678u, 0x1674u, 0x1670u, 0x166cu, 0x1668u, 0x1664u, 0x1658u, 0x165cu, 0x1660u, 0x1654u, 0x1650u, 0x164cu>::v) {  // the samples
        if (void* p = ptr<void>(g, off)) {
            obj_0x408e20(p);
            ::operator delete(p);
        }
        at<u32>(g, off) = 0;
    }
    if (void* p = ptr<void>(g, 0x1180)) {
        fn_0x408b70(p);
        ::operator delete(p);
    }
    at<u32>(g, 0x1180) = 0;
    for (unsigned off : Words<0x121cu, 0x1218u, 0x1214u, 0x1210u, 0x120cu, 0x1208u, 0x1204u, 0x1200u, 0x11fcu, 0x11e4u, 0x11ecu, 0x11e8u, 0x11f0u, 0x11e0u, 0x11dcu, 0x11d8u, 0x11d4u, 0x11d0u, 0x11ccu, 0x11c8u, 0x11c4u, 0x11f8u, 0x11f4u, 0x11c0u, 0x11bcu, 0x11b8u, 0x118cu, 0x1188u, 0x1184u, 0x1198u, 0x1194u, 0x1190u>::v)
        free_cc<GtTextureReference>(g, off);
    for (unsigned off : Words<0x11b4u, 0x11b0u, 0x11acu, 0x11a8u, 0x11a4u, 0x11a0u, 0x119cu>::v) free_cc<GtImage>(g, off);
    free_cc<GtTextureGroup>(g, 0x117c);
    for (unsigned off : Words<0x1648u, 0x1644u, 0x163cu, 0x1640u, 0x1638u>::v) free_cc<GtFont>(g, off);
#ifdef PUX_SUBST
    vdelete(g, 0x12dc);  // the camera (0x4134d0)
#else
    if (void* cam = ptr<void>(g, 0x12dc)) gamecamera_delete_0x4134d0(cam, 1);  // a C++ object natively
    at<u32>(g, 0x12dc) = 0;
#endif
    for (unsigned off : Words<0xccu, 0xd0u, 0xc8u, 0xc4u, 0xc0u, 0xbcu, 0xb8u, 0xb4u, 0xb0u, 0xacu, 0xa8u, 0xa4u, 0xa0u, 0x9cu, 0x98u>::v)
        vdelete(g, off);  // the menus (+0x94, the active one, is one of them)
    if (void* t = ptr<void>(g, 0x12b8)) {
        lang_free_0x411b00(t);
        ::operator delete(t);
    }
    at<u32>(g, 0x12b8) = 0;
    if (void* c = settings(g)) {
        config_dtor_0x40e470(c);
        ::operator delete(c);
    }
    at<u32>(g, 0x78) = 0;
    for (unsigned off : Words<0x70u, 0x6cu, 0x68u>::v) vdelete(g, off);  // joystick, mouse, keyboard
    if (void* s = ptr<void>(g, 0x12e0)) {
        fn_0x4086b0(s);
        ::operator delete(s);
    }
    at<u32>(g, 0x12e0) = 0;
    device(g)->Release();  // (also on a null device: Release tests it)
    at<u32>(g, 0x12d8) = 0;
    at<u8>(g, 0x23) = 0;
    at<u8>(g, 0x24) = 0;
}

// ---- 0x413fa0: the window messages ----------------------------------------------------
void game_window_message_0x413fa0(Game* g, void* wnd, u32 msg, u32 wparam, u32 lparam) {
    if (msg == 0x6) {  // WM_ACTIVATE: WA_ACTIVE or WA_CLICKACTIVE
        const u8 active = (wparam == 1 || wparam == 2) ? 1 : 0;
        at<u8>(g, 0x23) = active;
        if (GtDevice* d = device(g)) {
            if (active)
                d->Activate();
            else
                d->Deactivate();
        }
        if (void* m = ptr<void>(g, 0x6c)) vcall<void>(m, at<u8>(g, 0x23) ? 2 : 3);
        if (void* k = ptr<void>(g, 0x68)) {
            if (at<u8>(g, 0x23)) {
                vcall<void>(k, 2);
                for (unsigned off = 0x84; off <= 0x90; ++off) at<u8>(g, off) = 0;  // the keys
            } else {
                vcall<void>(k, 3);
            }
        }
        if (void* j = ptr<void>(g, 0x70)) vcall<void>(j, at<u8>(g, 0x23) ? 2 : 3);
        return;
    }
    if (msg == 0x102) {  // WM_CHAR
        const u32 ch = wparam;
        if (u8* menu = ptr<u8>(g, 0x98))
            if (u8* item = ptr<u8>(menu, 0x50)) {
                if (!crt::stricmp(text(g, 0x11), ptr<char>(item, 0x1c))) game_name_entry_0x423ec0(g, ch);
                if (!crt::stricmp(text(g, 0x30), ptr<char>(item, 0x1c))) game_chat_entry_0x423fe0(g, ch);
            }
        for (unsigned i = 0; i < 0x1f; ++i) at<u8>(g, 0x2a9 + i) = at<u8>(g, 0x2aa + i);  // rep movsb
        at<u8>(g, 0x2c8) = u8(ch);
        void* c = settings(g);
        // NOT YET PUE1's (10.4.5, 0x413fa0's review): PT-BR's Portuguese cheat words and
        // unlocks, remapped by position onto other strings; PUE1 has its own Swedish words
        // (docs/original/cheats.md): re-derive from PUE1's 0x413fa0.
        if (typed(g, 0x4419fc)) {  // "viagem"
            config_unlockf(c, exe::str(0x442848));  // "Vehicle: Utility"
            message(g, 0x442bb4);
        } else if (typed(g, 0x4419dc)) {  // "futebol"
            config_unlockf(c, exe::str(0x4419c8));  // "Vehicle: Sport"
            message(g, 0x442b90);
        } else if (typed(g, 0x442b88)) {  // "turismo": the bus
            at<u8>(g, 0x12b2) = 1;
            message(g, 0x442b64);
        } else if (typed(g, 0x442b5c)) {  // "cinema"
            config_unlockf(c, exe::str(0x4417cc));
            config_unlockf(settings(g), exe::str(0x4417b4));
            message(g, 0x442b3c);
        } else if (typed(g, 0x442b34)) {  // "gaivota"
            config_unlockf(c, exe::str(0x4417a0));
            config_unlockf(settings(g), exe::str(0x44178c));
            message(g, 0x442b18);
        } else if (typed(g, 0x442b0c)) {  // "internet"
            config_unlockf(c, exe::str(0x441774));
            config_unlockf(settings(g), exe::str(0x441760));
            message(g, 0x442aec);
        } else if (typed(g, 0x442ae0)) {  // "gugugames"
            config_unlockf(c, exe::str(0x441990));  // "Gamemode: Express"
            config_unlockf(settings(g), exe::str(0x44174c));
            config_unlockf(settings(g), exe::str(0x441738));
            message(g, 0x442a98);
        } else if (typed(g, 0x441968)) {  // "copa"
            config_unlockf(c, exe::str(0x441990));  // "Championship: Easy"
            config_unlockf(settings(g), exe::str(0x441774));
            config_unlockf(settings(g), exe::str(0x441760));
            message(g, 0x442a48);
        } else if (typed(g, 0x442a40)) {  // "filme": the aerial view toggled
            at<u8>(g, 0x129e) = !at<u8>(g, 0x129e);
            message(g, at<u8>(g, 0x129e) ? 0x442a24 : 0x44264c);
        } else if (typed(g, 0x4418c0)) {  // "showpoints"
            at<u8>(g, 0x12b0) = !at<u8>(g, 0x12b0);
            message(g, at<u8>(g, 0x12b0) ? 0x44189c : 0x441878);
        } else if (typed(g, 0x44186c)) {  // "showlines"
            at<u8>(g, 0x12b1) = !at<u8>(g, 0x12b1);
            message(g, at<u8>(g, 0x12b1) ? 0x441858 : 0x441844);
        } else {
            return;
        }
        at<i64>(g, 0x1108) = 300000;  // the message for 3 s
        fn_0x409410(ptr<void>(g, 0x165c), 0, 0);
        return;
    }
    if (msg == 0x104) {  // WM_SYSKEYDOWN: Alt+Enter toggles fullscreen
        if (wparam == 0xd && (lparam & 0x20000000)) {
            const int32_t w = at<int32_t>(g, 0x3c), h = at<int32_t>(g, 0x40);
            at<u8>(g, 0x38) = !at<u8>(g, 0x38);
            game_set_mode_0x41b7f0(g, w, h);
        }
        return;
    }
    for (unsigned off : Words<0x6cu, 0x68u, 0x70u>::v)  // mouse, keyboard, joystick
        if (void* d = ptr<void>(g, off)) vcall<void>(d, 5, wnd, msg, wparam, lparam);
}

// ---- 0x414500: the log, the console's lines -----------------------------------------
void game_log_line_0x414500(void* g, const char* text) {
    if (void* oldest = ptr<void>(g, 0x708)) crt::free(oldest);
    for (unsigned off = 0x708; off != 0x30c; off -= 4) at<u32>(g, off) = at<u32>(g, off - 4);  // 0xff words
    const i64 t = at<i64>(g, 0x10e0);  // _alldiv, _allrem: signed
    char line[0x400];
    // 0x441a08 "%02d%:%02d:%02d:%02d %s" as msvcrt prints it.
    crt::sprintf(line, "%02d:%02d:%02d:%02d %s", int32_t(t / 360000000 % 24), int32_t(t / 6000000 % 24),
                 int32_t(t / 100000 % 60), int32_t(t / 1000 % 100), text);
    set_ptr(g, 0x30c, crt::strdup(line));
}

// ---- 0x423ec0, 0x423fe0: the text entries ---------------------------------------------
namespace startup_detail {
// The switch of both (characters 0..0x1b by table, the rest the default):
// 0 nothing, 1 backspace, 2 return, 3 the character added.
constexpr u8 kNameKind[0x1c] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 3, 3, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2};  // 0x423fb8
constexpr u8 kAddressKind[0x1c] = {2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 2, 3, 3, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2};  // 0x42407c
inline u8 kind(const u8* table, char ch) {
    const int32_t c = int8_t(ch);  // movsx; above 0x1b (unsigned) is the default
    return u32(c) > 0x1b ? 3 : table[c];
}
}  // namespace startup_detail

void game_name_entry_0x423ec0(Game* g, u32 wch) {
    char buf[0x100] = {};
    if (!at<u8>(g, 0x2a8)) crt::strcpy(buf, player_name_0x42b4f0(ptr<void>(g, 0x12d0)));
    at<u8>(g, 0x2a8) = 0;
    const char ch = char(wch);
    switch (kind(kNameKind, ch)) {
        case 1:
            if (const u32 n = crt::strlen(buf)) buf[n - 1] = 0;
            break;
        case 2:
            return;
        case 3:
            if (const u32 n = crt::strlen(buf); n < 6) buf[n] = ch, buf[n + 1] = 0;
            break;
        default:
            break;
    }
    player_set_name(ptr<void>(g, 0x12d0), buf);  // 0x42b680
}

void game_chat_entry_0x423fe0(Game* g, u32 wch) {
    const char ch = char(wch);
    char* s = &at<char>(g, 0x108c);
    switch (kind(kAddressKind, ch)) {
        case 1:
            if (const u32 n = crt::strlen(s)) s[n - 1] = 0;
            break;
        case 3:
            // fcomp 150 (0x43c984); and ax, 0x4100: added unless wider than 150.
            if (!(X(gtfont_string_width(ptr<GtFont>(g, 0x163c), s)) > X(150.0f))) {
                const u32 n = crt::strlen(s);
                s[n] = ch, s[n + 1] = 0;
            }
            break;
        default:
            break;
    }
}

// ---- 0x414630: the message pump -------------------------------------------------------
bool message_pump_0x414630() {
    sys::Msg m;
    bool alive = true;
    if (sys::peek_message(&m)) {
        do {
            if (m.message == sys::kWmQuit) {
                alive = false;
            } else {
                sys::translate_message(&m);
                sys::dispatch_message(&m);
            }
        } while (sys::peek_message(&m));
    }
    return alive;
}

// ---- 0x42b950, 0x42b9c0: the dialog and window procedures ------------------------------
long PUX_STDCALL dialog_proc_0x42b950(void*, u32 msg, u32 wparam, u32) {
    if (msg == 0x111) {  // WM_COMMAND
        switch ((wparam & 0xffff) - 2) {
            case 0: sys::post_quit(0); break;  // Cancel
            case 1: sys::post_quit(4); break;  // gtSoftware (PUE1: 4; PT-BR 6)
            case 2: sys::post_quit(2); break;  // gtDirect3D
            case 4: sys::post_quit(1); break;  // gt3DFX
            // PUE1 has no gtDirect3D2 button: its id 5 is the table's default (0x42b9a8)
            default: break;
        }
    }
    return 0;
}

long PUX_STDCALL window_proc_0x42b9c0(void* wnd, u32 msg, u32 wparam, u32 lparam) {
    if (msg == 0x10) {  // WM_CLOSE
        sys::post_quit(0);
        return 1;
    }
    if (Game* g = global_game()) game_window_message_0x413fa0(g, wnd, msg, wparam, lparam);
    return sys::def_window_proc(wnd, msg, wparam, lparam);
}

// ---- 0x42ba10: WinMain ---------------------------------------------------------------
int PUX_STDCALL win_main_0x42ba10(void* instance, void*, const char* cmdline, int show) {
    char cmd[0x3f0];
    if (cmdline)
        crt::strcpy(cmd, cmdline);
    else
        cmd[0] = 0;  // (the original appends "" to its stack as it finds it)
    crt::strlwr(cmd);
    sys::OsVersion ver = {};
    ver.size = 0x94;
    sys::get_version(&ver);
    const bool nt = ver.platform == 2;  // VER_PLATFORM_WIN32_NT
    if (!crt::strstr(cmd, exe::str(0x442338))) {  // "-driver": the renderer dialog
        if (void* dlg = sys::create_dialog(instance, nt && int32_t(ver.major) < 5 ? 0x66 : 0x65, dialog_proc_0x42b950)) {
            sys::show_window(dlg, 5);
            sys::update_window(dlg);
            sys::Msg m;
            while (sys::get_message(&m)) {
                sys::translate_message(&m);
                sys::dispatch_message(&m);
            }
            sys::destroy_window(dlg);
            u32 name;
            switch (m.wparam) {
                // PUE1 (0x42bb7f..): 1 3DFX, 4 software, 3 OpenGL, 2 Direct3D; no gtDirect3D2
                case 1: name = 0x4422a8; break;  // gt3DFX
                case 4: name = 0x44229c; break;  // gtSoftware
                case 3: name = 0x4422bc; break;  // gtOpenGL
                case 2: name = 0x4422b0; break;  // gtDirect3D
                default: return 0;               // cancelled
            }
            crt::strcat(cmd, exe::str(0x44232c));  // " -driver "
            crt::strcat(cmd, exe::str(name));
        }
    }
    if (sys::get_drive_type(nullptr) == 5) {  // DRIVE_CDROM
        crt::strcat(cmd, exe::str(0x442324));  // " -cdrun"
        if (nt) crt::strcat(cmd, exe::str(0x442314));  // " -disablemusic"
    }
    if (nt && int32_t(ver.major) < 5) crt::strcat(cmd, exe::str(0x442304));  // " -stdkeyboard"
    sys::set_env(exe::str(0x4422ec), exe::str(0x442300));  // FX_GLIDE_NO_SPLASH=1
    crt::srand(u32(sys::time()));
    sys::WndClassEx wc;
    wc.size = 0x30;
    wc.style = 3;  // CS_HREDRAW | CS_VREDRAW
    wc.proc = window_proc_0x42b9c0;
    wc.cls_extra = 0;
    wc.wnd_extra = 0;
    wc.instance = instance;
    wc.icon = sys::load_icon(nullptr, 0x7f00);  // IDI_APPLICATION
    wc.cursor = sys::load_cursor(nullptr, 0x7f00);  // IDC_ARROW
    wc.background = reinterpret_cast<void*>(static_cast<decltype(sizeof 0)>(0xc));  // (HBRUSH)0xc
    wc.menu = nullptr;
    wc.class_name = exe::str(0x4422d8);  // "PickupExpressClass"
    wc.icon_small = sys::load_icon(nullptr, 0x7f00);
    sys::register_class(&wc);
    // A 512 x 384 client area: SM_CYSIZEFRAME (0x21) and SM_CYCAPTION (4).
    const int frame = sys::get_system_metrics(0x21);
    const int h = sys::get_system_metrics(4) + 2 * frame + 0x180;
    const int w = 2 * sys::get_system_metrics(0x21) + 0x200;
    void* wnd = sys::create_window(0, exe::str(0x4422d8), exe::str(0x4422c8), 0x06c00000, int(0x80000000), int(0x80000000), w, h,
                                   nullptr, nullptr, instance, nullptr);  // "Pickup Express", CW_USEDEFAULT
    if (wnd) {
        sys::show_window(wnd, show);
        sys::update_window(wnd);
        void* p = ::operator new(kGameSize);
        set_global_game(p ? game_ctor_0x411ec0(static_cast<Game*>(p), instance, wnd, cmd) : nullptr);
        if (game_init_0x412840(global_game())) {
            while (message_pump_0x414630()) {
                frame_tick<X>(global_game());
                frame_render_0x4146a0<X>(global_game());
            }
        }
        if (Game* g = global_game()) {
            game_dtor_0x412800(g);
            ::operator delete(g);
        }
        set_global_game(nullptr);
        sys::destroy_window(wnd);
    }
    sys::unregister_class(exe::str(0x4422d8), instance);
    return 0;
}

#ifndef PUX_SUBST
int game_main(const char* cmdline, int show) { return win_main_0x42ba10(sys::arena_handle(), nullptr, cmdline, show); }
#endif

}  // namespace pux::pue1::game
