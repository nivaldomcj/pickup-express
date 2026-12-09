// The game's start-up, window and shutdown (startup.h), ported from the
// assembly: 0x411930-0x412489, 0x412160-0x413472, 0x412ea0-0x414083,
// 0x413a30-0x4147d9, 0x414130-0x414953, 0x423c00-0x4249cc, 0x42b700-0x42cd88.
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

namespace pux::pue2::game {

// ---- the Game's vtables --------------------------------------------------------------
#ifndef PUX_SUBST
namespace startup_vt {
// +0: slot 0 the menu action (0x41f9d0); +4: the CcCallback base, slot 0 the
// loading progress (0x41f860). (Cc's own calls through the +4 base expect a
// C++ CcCallback there, whose vtable pointer is 8 bytes natively: see
// town.h's scene load.)
void* const kGame[1] = {slot(&menu_action_0x41f9d0<pux::cc::Real>)};
void* const kGameCallback[1] = {slot(&loading_progress_0x41f860<pux::cc::Real>)};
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
inline GtDevice* device(Game* g) { return ptr<GtDevice>(g, 0x12cc); }
inline void* settings(Game* g) { return ptr<void>(g, 0x68); }
inline char* text(Game* g, u32 id) { return lang_get_0x411850(ptr<void>(g, 0x12ac), id); }

// The final vtables (+0 0x43c8bc, +4 0x43c8b8).
inline void set_game_vtables(Game* g) {
#ifdef PUX_SUBST
    at<u32>(g, 0x0) = 0x43c8bc;
    at<u32>(g, 0x4) = 0x43c8b8;
#else
    set_vtable(g, startup_vt::kGame);
    at<u32>(g, 0x4) = pux::cc::ptr_bits(const_cast<void**>(startup_vt::kGameCallback));
#endif
}

// The package types not taken (+0x11 clear) in the game's list +0x1250.
inline int32_t free_package_types(Game* g) {
    int32_t n = 0;
    for (u8* p = leaf_detail::step(g, 0x1240, nullptr, 0x4); p; p = leaf_detail::step(g, 0x1240, p, 0x4))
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
    return crt::strnicmp(&at<char>(g, 0x2bd) - n, s, n) == 0;
}
inline void message(Game* g, u32 str) { crt::strcpy(&at<char>(g, 0x2bd), exe::str(str)); }
}  // namespace startup_detail
using namespace startup_detail;

// ---- 0x411930: the constructor -------------------------------------------------------
Game* game_ctor_0x411930(Game* g, void* instance, void* wnd, const char* cmdline) {
#ifdef PUX_SUBST
    at<u32>(g, 0x0) = 0x43c8c0;                 // the +0 base's vtable while constructing
    at<u32>(g, 0x4) = exe::ref<u32>(0x43c210);  // CcCallback's vftable (Cc.dll's, from its import slot)
#endif
    at<u32>(g, 0x278) = 1;
    at<u32>(g, 0x27c) = 1;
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
    for (unsigned off : Words<0x280u, 0x284u, 0x288u, 0x28cu, 0x290u, 0x294u, 0x298u, 0x30u, 0x34u, 0x54u>::v) at<u32>(g, off) = 0;
    for (unsigned off : Words<0x29cu, 0x25u, 0x26u, 0x27u>::v) at<u8>(g, off) = 0;
    crt::memset(&at<u8>(g, 0x29d), 0, 0x20);  // the typed characters (rep stosd)
    at<u8>(g, 0x2fd) = 0;
    at<u8>(g, 0x2fe) = 0;
    crt::memset(&at<u8>(g, 0x300), 0, 0x400);
    for (unsigned i = 0; i < 0x20; ++i) {  // 32 entries of 0x4c from +0x70c
        const unsigned e = 0x700 + 0x4c * i;
        at<u32>(g, e) = 0xffffffffu;
        crt::strcpy(&at<char>(g, e + 0x4), exe::str(0x4428f0));  // ""
        crt::strcpy(&at<char>(g, e + 0xc), exe::str(0x4428f0));
    }
    at<u8>(g, 0x10a0) = 1;
    for (unsigned off : Words<0x10a4u, 0x10a8u, 0x10acu, 0x10b0u, 0x60u, 0x5cu, 0x64u, 0x68u>::v) at<u32>(g, off) = 0;
    at<u32>(g, 0x1290) = 2;
    for (unsigned off : Words<0x1294u, 0x1295u, 0x1296u>::v) at<u8>(g, off) = 0;
    at<u32>(g, 0x1298) = 0x420c0000;  // 35.0
    for (unsigned off : Words<0x12a8u, 0x12a9u, 0x12aau, 0x12abu>::v) at<u8>(g, off) = 0;
    for (unsigned off = 0x1174; off <= 0x1218; off += 4) at<u32>(g, off) = 0;
    for (unsigned off : Words<0x1220u, 0x1224u, 0x1228u, 0x122cu, 0x1230u, 0x1238u, 0x123cu, 0x1240u, 0x1244u, 0x1234u, 0x1264u>::v)
        at<u32>(g, off) = 0;
    at<u32>(g, 0x1258) = 0xffffffffu;
    for (unsigned off : Words<0x1268u, 0x126cu, 0x1270u, 0x1274u, 0x12acu, 0x12b0u, 0x12b4u, 0x12b8u>::v) at<u32>(g, off) = 0;
    at<u32>(g, 0x12bc) = 1;
    at<u32>(g, 0x12c0) = 3;
    for (unsigned off : Words<0x12c4u, 0x12c8u, 0x12ccu, 0x12d0u, 0x12d4u>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x12d8; off <= 0x12dc; ++off) at<u8>(g, off) = 0;
    crt::memset(&at<u8>(g, 0x12e0), 0, 0x320);
    at<u8>(g, 0x1600) = 0;
    at<u8>(g, 0x1601) = 1;
    at<u8>(g, 0x1602) = 0;
    for (unsigned off = 0x1608; off <= 0x1620; off += 8) at<i64>(g, off) = -100000;  // -1 s
    for (unsigned off = 0x1603; off <= 0x1606; ++off) at<u8>(g, off) = 1;
    for (unsigned off : Words<0x162cu, 0x1630u, 0x1634u, 0x1628u, 0x1638u>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x88; off <= 0xc4; off += 4) at<u32>(g, off) = 0;
    for (unsigned off : Words<0x8u, 0xcu, 0x10u, 0x14u>::v) at<u32>(g, off) = 0;
    at<u8>(g, 0x18) = 0;
    at<u32>(g, 0x1c) = 0;
    for (unsigned off : Words<0x20u, 0x21u, 0x22u>::v) at<u8>(g, off) = 0;
    for (unsigned off = 0x163c; off <= 0x1670; off += 4) at<u32>(g, off) = 0;
    for (unsigned off = 0x10b8; off <= 0x10fc; off += 4) at<u32>(g, off) = 0;
    at<u32>(g, 0x111c) = 0;
    at<u32>(g, 0x1120) = 0;
    at<u8>(g, 0x1124) = 0;
    for (unsigned off : Words<0x1128u, 0x1130u, 0x1134u>::v) at<u32>(g, off) = 0;
    for (unsigned off = 0x1100; off <= 0x1114; off += 4) at<u32>(g, off) = 0;
    for (unsigned off = 0x1138; off <= 0x114c; off += 4) at<u32>(g, off) = 0;
    at<u32>(g, 0x1164) = 1;
    at<u32>(g, 0x116c) = 1;
    at<u32>(g, 0x1168) = 2;
    at<u32>(g, 0x1170) = 3;
    for (unsigned off : Words<0x1278u, 0x127cu, 0x1280u, 0x1284u, 0x1288u, 0x128cu>::v) at<u32>(g, off) = 0;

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
            if (!crt::strcmp(key, exe::str(0x4416f8)) && crt::strlen(value)) {  // "driver"
                if (char* p = ptr<char>(g, 0x30)) crt::free(p);
                set_ptr(g, 0x30, crt::strdup(value));
            } else if (!crt::strcmp(key, exe::str(0x4416ec)) && crt::strlen(value)) {  // "language"
                if (char* p = ptr<char>(g, 0x34)) crt::free(p);
                set_ptr(g, 0x34, crt::strdup(value));
            } else if (!crt::strcmp(key, exe::str(0x4416e0))) {  // "fullscreen"
                at<u8>(g, 0x38) = 1;
            } else if (!crt::strcmp(key, exe::str(0x4416d4))) {  // "windowed"
                at<u8>(g, 0x38) = 0;
            } else if (!crt::strcmp(key, exe::str(0x4416c8))) {  // "stdkeyboard"
                at<u8>(g, 0x22) = 1;
            } else if (!crt::strcmp(key, exe::str(0x4416c0))) {  // "cdrun"
                at<u8>(g, 0x20) = 1;
            } else if (!crt::strcmp(key, exe::str(0x4416b0))) {  // "disablemusic"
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

// ---- 0x412120: the destructor --------------------------------------------------------
void game_dtor_0x412120(Game* g) {
    set_game_vtables(g);
    game_shutdown_0x412ea0(g);
    if (char* p = ptr<char>(g, 0x34)) crt::free(p);
    if (char* p = ptr<char>(g, 0x30)) crt::free(p);
}

// ---- 0x412160: init ------------------------------------------------------------------
namespace startup_detail {
// (PT-BR reads Menu\Help.txt into lines here, load_help; PUE2 has no help screen.)
// UI string 0x73 (PT-BR 0x75) cut at its newlines into 0x4428f8 (255 lines at most, then a 0).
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

bool game_init_0x412160(Game* g) {
    game_shutdown_0x412ea0(g);
    at<u8>(g, 0x25) = 1;
    // The settings file in the user's Local Settings\Application Data
    // (SHGetFolderPathA, CSIDL_LOCAL_APPDATA), else C:\.
    char path[0x104] = {};  // (left as the stack when SHGetFolderPathA fails, in the original)
    void* lib = sys::load_library(exe::str(0x4418e0));  // "shfolder.dll"
    sys::FolderPathFn folder = nullptr;
    if (lib && (folder = reinterpret_cast<sys::FolderPathFn>(sys::get_proc_address(lib, exe::str(0x4418cc)))))  // "SHGetFolderPathA"
        folder(nullptr, 0x1c, nullptr, 0, path);
    else
        crt::sprintf(path, exe::str(0x4418c8));  // "C:\"
    if (lib) sys::free_library(lib);
    const u32 n = crt::strlen(path);
    const char last = n ? path[n - 1] : 0;  // (the original reads the byte before an empty path)
    crt::strcat(path, last == '\\' ? exe::str(0x44045c) : exe::str(0x4418bc));  // "Pickup.cfg", "\Pickup.cfg" (PUE2's name)
    void* cp = ::operator new(cfg::kSize);
    set_ptr(g, 0x68, cp ? config_ctor_0x40e2b0(cp, g, path) : nullptr);
    if (!config_load_0x40e410(settings(g))) {
        // The locked items of a first run.
        // PUE2's ten (0x412160): Chinatown, Docks and UpnDown express and bomb, the
        // championship's Medium and Hard, the Stuntrace and Hotgoods modes.
        for (u32 item : Words<0x4418a4u, 0x44188cu, 0x441878u, 0x441864u, 0x44184cu, 0x441838u, 0x441820u, 0x44180cu, 0x4417f8u, 0x4417e4u>::v)
            config_lockf(settings(g), exe::str(item));
    }
    // The renderer: -driver or gtSoftware, + ".dll".
    char buf[0x100];
    const char* drv = ptr<char>(g, 0x30);
    crt::strcpy(buf, drv && crt::strlen(drv) >= 1 ? drv : exe::str(0x4417d8));  // "gtSoftware"
    crt::strcat(buf, exe::str(0x4417d0));                                     // ".dll"
    set_ptr(g, 0x12cc, GtOpenDevice(buf, ptr<HWND__>(g, 0x2c)));
    if (!device(g)) return false;
    if (!device(g)->Init()) {
        game_shutdown_0x412ea0(g);
        return false;
    }
    if (!game_set_mode_0x41b4a0(g, 0x280, 0x1e0)) return false;
    GtTextureGroup* tg = cc_new<GtTextureGroup>(device(g));
    set_ptr(g, 0x1174, tg);
    tg->AddSearchPath(xstr(0x4417c8));                               // "Menu"
    ptr<GtTextureGroup>(g, 0x1174)->AddSearchPath(xstr(0x440100));  // "."
    at<u8>(g, 0x26) = 1;
    // The language: -language or swedish (PUE2; PT-BR portuguese), its first letter capitalised, + ".lang".
    const char* language = ptr<char>(g, 0x34);
    crt::strcpy(buf, language ? language : exe::str(0x4417c0));  // "swedish"
    buf[0] = static_cast<char>(crtx::toupper(static_cast<int8_t>(buf[0])));
    if (void* t = ptr<void>(g, 0x12ac)) {
        lang_free_0x411580(t);
        ::operator delete(t);
    }
    void* tp = ::operator new(8);
    void* table = tp ? lang_init_0x411540(tp, buf) : nullptr;
    set_ptr(g, 0x12ac, table);
    char file[0x104];
    crt::strcpy(file, buf);
    crt::strcat(file, exe::str(0x4417b8));  // ".lang"
    lang_load_0x4115e0(table, file);
    sys::set_window_text(wnd_of(g), text(g, 0x37));
    // The menu font and the intro image with UI string 0x3a at the bottom right.
    GtFont* font = cc_new<GtFont>(device(g), xstr(0x4417b0));  // "Fonts"
    set_ptr(g, 0x1634, font);
    font->Load(xstr(0x44179c));  // "Fonts\font150.fnt"
    {
#ifdef PUX_SUBST
        GtImage intro;
        GtImage* img = &intro;
#else
        GtImage* img = cc_new<GtImage>();  // natively in the arena (the original's is on the stack)
#endif
        if (img->LoadAs(xstr(0x44178c), device(g)->GetScreenFormat(), false, true)) {  // "Menu\Intro.gti"
            device(g)->WriteScreen(img, 0, 0);
            GtFont* f = ptr<GtFont>(g, 0x1634);
            f->halign = GTFONTALIGN_END;
            f->valign = GTFONTALIGN_END;
            char* s = text(g, 0x38);
            GtDevice* d = device(g);
            const float y = F(X(d->screen_h) - X(10.0f));  // 0x43c55c
            const float x = F(X(d->screen_w) - X(10.0f));
            ptr<GtFont>(g, 0x1634)->Print(x, y, s);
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
    } fonts[] = {{0x162c, 0x441778}, {0x1628, 0x441764}, {0x1630, 0x441750}, {0x1638, 0x44173c}};  // fontdel, system8, minifont, siffror
    for (const auto& ft : fonts) {
        GtFont* fo = cc_new<GtFont>(device(g), xstr(0x4417b0));
        set_ptr(g, ft.off, fo);
        fo->Load(xstr(ft.file));
    }
    // The camera: a CcCamera with GameCamera's vtable (0x43c8c8).
#ifdef PUX_SUBST
    void* camp = ::operator new(0x9e4);
    CcCamera* cam = nullptr;
    if (camp) {
        cam = new (camp, Place{}) CcCamera();
        at<u32>(cam, 0x0) = 0x43c8c8;
    }
#else
    CcCamera* cam = cc_new<GameCamera>();
#endif
    set_ptr(g, 0x12d0, cam);
    {
        GtDevice* d = device(g);
        cam->SetWindow(d->clip_x0, d->clip_y0, d->clip_x1, d->clip_y1);
        const float cy = F((X(d->clip_y1) - X(d->clip_y0)) * X(0.5f) + X(d->clip_y0));  // 0x43c524
        const float cx = F((X(d->clip_x1) - X(d->clip_x0)) * X(0.5f) + X(d->clip_x0));
        ptr<CcCamera>(g, 0x12d0)->SetCentre(cx, cy);
        ptr<CcCamera>(g, 0x12d0)->SetClippingDist(0.01f, 100.0f);  // 0x3c23d70a, 0x42c80000
        ptr<CcCamera>(g, 0x12d0)->SetMatrixRotation();
        ptr<CcCamera>(g, 0x12d0)->SetFov(70.0f);  // 0x428c0000
        ptr<CcCamera>(g, 0x12d0)->lod = 1;
    }
    // The sound device: 3D, else 2D, else off (the 2D device failing too).
    {
        void* p = ::operator new(0x8c);
        set_ptr(g, 0x12d4, p ? fn_0x40a1d0(p, g) : nullptr);
        u32 msg = 0x441708;  // "Sound - Using 3D"
        if (!vcall<u8>(ptr<void>(g, 0x12d4), 1, wnd_of(g))) {
            if (void* s = ptr<void>(g, 0x12d4)) {
                fn_0x408620(s);
                ::operator delete(s);
            }
            void* q = ::operator new(0x88);
            set_ptr(g, 0x12d4, q ? fn_0x409ff0(q, g) : nullptr);
            msg = vcall<u8>(ptr<void>(g, 0x12d4), 1, wnd_of(g)) ? 0x441728 : 0x44171c;  // "Sound - Using 2D", "Sound - Off"
        }
        sys::log(g, exe::str(msg));
        if (void* s = ptr<void>(g, 0x12d4)) vcall<void>(s, 4, config_get_28_0x40ede0(settings(g)));  // the volume
        set_ptr(g, 0x1178, vcall<void*>(ptr<void>(g, 0x12d4), 9));
    }
    // The input devices: mouse, keyboard (window messages with -stdkeyboard,
    // else DirectInput), joystick; the keyboard must start.
    {
        void* m = ::operator new(0x10);
        set_ptr(g, 0x60, m ? dimouse_ctor_0x410220(m, wnd_of(g)) : nullptr);
        void* k = ::operator new(0x10);
        if (at<u8>(g, 0x22))
            set_ptr(g, 0x5c, k ? winkbd_ctor_0x40fc30(k, wnd_of(g)) : nullptr);
        else
            set_ptr(g, 0x5c, k ? dikbd_ctor_0x40fed0(k, wnd_of(g)) : nullptr);
        void* j = ::operator new(0xa0);
        set_ptr(g, 0x64, j ? dijoy_ctor_0x410650(j, wnd_of(g)) : nullptr);
        at<u32>(g, 0x6c) = 0;
        at<u32>(g, 0x70) = 0;
        at<u32>(g, 0x74) = 0;
        for (unsigned off = 0x78; off <= 0x84; ++off) at<u8>(g, off) = 0;
        if (!vcall<u8>(ptr<void>(g, 0x5c), 1)) return false;
    }
    // The network links.
    {
        void* p = ::operator new(0xfc);
        set_ptr(g, 0x10a4, p ? fn_0x402e70(p) : nullptr);  // UdpHost
        p = ::operator new(0x88);
        set_ptr(g, 0x10a8, p ? fn_0x4040e0(p) : nullptr);  // UdpClient
        p = ::operator new(0xfc);
        set_ptr(g, 0x10ac, p ? fn_0x4011c0(p) : nullptr);  // IpxHost?
        p = ::operator new(0x90);
        set_ptr(g, 0x10b0, p ? fn_0x401c20(p) : nullptr);  // IpxClient
    }
    // The portraits; one that does not load is freed.
    for (u32 name : Words<0x44047cu, 0x4404ccu, 0x4404d4u, 0x441700u, 0x4404c0u, 0x4404dcu, 0x4404b8u, 0x4404c8u>::v) {
        // PUE2's: Biker, Dakha, Diana, Johnny, Sarah, Silvio, Spike, Yio (PT-BR: Benny, Biker,
        // Johnny, Dakha, Diana, Penny, Spike, Sarah)
        void* p = ::operator new(0x20);
        void* o = p ? character_ctor_0x40e0e0(p, g, exe::str(name)) : nullptr;
        if (!character_load_0x40e210(o) && o) {
            character_dtor_0x40e170(o);
            ::operator delete(o);
        }
    }
    // The content: at least one of each.
    if (int32_t(leaf_detail::count(g, 0x1238, 0x0)) < 1) return false;  // characters
    vehicles_scan_0x424030(g);
    if (int32_t(leaf_detail::count(g, 0x123c, 0x4)) < 1) return false;
    // (PT-BR scans its sponsors here: PUE2 has none.)
    packages_scan_0x4241b0(g);
    if (free_package_types(g) < 1) return false;
    towns_scan_0x423e60(g);
    if (int32_t(leaf_detail::count(g, 0x1234, 0x110)) < 1) return false;
    menus_build_0x4245c0(g);
    menu_graphics_0x426830(g);
    general_sounds_0x426f80(g);
    set_ptr(g, 0x1264, ::operator new(u32(free_package_types(g)) << 2));
    load_credits(g);  // (PT-BR reads Menu\Help.txt first: PUE2 has no help text)
    // CD audio, its mixer volume unless -disablemusic, the first track.
    fn_0x424250(g);
    const float cd_volume = config_get_2c_0x40ee00(settings(g));
    if (!at<u8>(g, 0x21)) {
        u32 value = u32(static_cast<int32_t>(static_cast<i64>(X(cd_volume) * X(65535.0f))));  // 0x43c8c4, _ftol
        sys::MixerDetails d = {0x18, at<u32>(g, 0x1c), 1, 0, 4, &value};
        sys::mixer_set_details(0, &d, 0);
    }
    fn_0x4243e0(g, 2);
    clock_reset(g);
    sys::set_window_text(wnd_of(g), text(g, 0));
    at<u8>(g, 0x1602) = 1;
    return true;
}

// ---- 0x412ea0: shutdown --------------------------------------------------------------
void game_shutdown_0x412ea0(Game* g) {
    // The CD volume read back from the mixer (0 with -disablemusic or when
    // the mixer fails).
    if (settings(g)) {
        float v = 0.0f;
        if (!at<u8>(g, 0x21)) {
            u32 value = 0;
            sys::MixerDetails d = {0x18, at<u32>(g, 0x1c), 1, 0, 4, &value};
            if (sys::mixer_get_details(0, &d, 0) == 0)
                v = F(X(static_cast<i64>(value)) * X(__builtin_bit_cast(float, 0x37800080u)));  // 1/65535 (0x43c910)
        }
        config_set_2c_0x40ee10(settings(g), v);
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
    if (void* town = ptr<void>(g, 0x12b0)) {
        obj_0x42c920(town);
        at<u32>(g, 0x12b0) = 0;
    }
    while (void* p = ptr<void>(g, 0x1224)) vcall<void*>(p, 0, 1u);  // the players
    if (settings(g))
        if (u8* s = ptr<u8>(g, 0x12d4)) config_set_28_0x40edf0(settings(g), at<float>(s, 0xc));  // the effects volume
    if (settings(g) && at<u8>(g, 0x1602) && int32_t(leaf_detail::count(g, 0x1238, 0x0)) > 1) config_save_0x40e7f0(settings(g));
    ::operator delete(ptr<void>(g, 0x1264));
    at<u32>(g, 0x1264) = 0;
    // The credit lines (the table is not cleared). PUE2 has no help text (PT-BR frees its lines too).
    for (u32 i = 0; line_word(kCreditLines, i); ++i) ::operator delete(pux::cc::ptr_from_bits<void>(line_word(kCreditLines, i)));
    for (unsigned list : Words<0x1234u, 0x1220u, 0x123cu, 0x1240u>::v)  // towns, tasks, vehicle types, package types
        while (void* p = ptr<void>(g, list)) vcall<void*>(p, 0, 1u);
    // (PUE2 has no sponsors: PT-BR deletes its list here.)
    for (unsigned off : Words<0x10b0u, 0x10acu, 0x10a8u, 0x10a4u>::v) {  // the network links (slot 3: delete)
        if (void* p = ptr<void>(g, off)) vcall<void*>(p, 3, 1u);
        at<u32>(g, off) = 0;
    }
    for (unsigned off : Words<0x1670u, 0x166cu, 0x1668u, 0x1664u, 0x1660u, 0x165cu, 0x1658u, 0x1654u, 0x1648u, 0x164cu, 0x1650u, 0x1644u, 0x1640u, 0x163cu>::v) {  // the samples
        if (void* p = ptr<void>(g, off)) {
            obj_0x408d80(p);
            ::operator delete(p);
        }
        at<u32>(g, off) = 0;
    }
    if (void* p = ptr<void>(g, 0x1178)) {
        fn_0x408ae0(p);
        ::operator delete(p);
    }
    at<u32>(g, 0x1178) = 0;
    for (unsigned off : Words<0x1218u, 0x1214u, 0x1210u, 0x120cu, 0x1208u, 0x1204u, 0x1200u, 0x11fcu, 0x11f8u, 0x11e0u, 0x11e8u, 0x11e4u, 0x11ecu, 0x11dcu, 0x11d8u, 0x11d4u, 0x11d0u, 0x11ccu, 0x11c8u, 0x11c4u, 0x11c0u, 0x11f4u, 0x11f0u, 0x11bcu, 0x11b8u, 0x11b4u, 0x1184u, 0x1180u, 0x117cu, 0x1190u, 0x118cu, 0x1188u>::v)
        free_cc<GtTextureReference>(g, off);
    for (unsigned off : Words<0x11acu, 0x11a8u, 0x11a4u, 0x11a0u, 0x119cu, 0x1198u, 0x11b0u, 0x1194u>::v) free_cc<GtImage>(g, off);  // PUE2: no Info-help
    free_cc<GtTextureGroup>(g, 0x1174);
    for (unsigned off : Words<0x1638u, 0x1634u, 0x162cu, 0x1630u, 0x1628u>::v) free_cc<GtFont>(g, off);
#ifdef PUX_SUBST
    vdelete(g, 0x12d0);  // the camera (0x412e80)
#else
    if (void* cam = ptr<void>(g, 0x12d0)) gamecamera_delete_0x412e80(cam, 1);  // a C++ object natively
    at<u32>(g, 0x12d0) = 0;
#endif
    for (unsigned off : Words<0xc0u, 0xc4u, 0xbcu, 0xb8u, 0xb4u, 0xb0u, 0xacu, 0xa8u, 0xa4u, 0xa0u, 0x9cu, 0x98u, 0x94u, 0x90u, 0x8cu>::v)
        vdelete(g, off);  // the menus (+0x94, the active one, is one of them)
    if (void* t = ptr<void>(g, 0x12ac)) {
        lang_free_0x411580(t);
        ::operator delete(t);
    }
    at<u32>(g, 0x12ac) = 0;
    if (void* c = settings(g)) {
        config_dtor_0x40e320(c);
        ::operator delete(c);
    }
    at<u32>(g, 0x68) = 0;
    for (unsigned off : Words<0x64u, 0x60u, 0x5cu>::v) vdelete(g, off);  // joystick, mouse, keyboard
    if (void* s = ptr<void>(g, 0x12d4)) {
        fn_0x408620(s);
        ::operator delete(s);
    }
    at<u32>(g, 0x12d4) = 0;
    device(g)->Release();  // (also on a null device: Release tests it)
    at<u32>(g, 0x12cc) = 0;
    at<u8>(g, 0x25) = 0;
    at<u8>(g, 0x26) = 0;
}

// ---- 0x413a30: the window messages ----------------------------------------------------
void game_window_message_0x413a30(Game* g, void* wnd, u32 msg, u32 wparam, u32 lparam) {
    if (msg == 0x6) {  // WM_ACTIVATE: any state but WA_INACTIVE (PUE2; PT-BR: WA_ACTIVE or WA_CLICKACTIVE)
        const u8 active = wparam != 0 ? 1 : 0;
        at<u8>(g, 0x25) = active;
        if (GtDevice* d = device(g)) {
            if (active)
                d->Activate();
            else
                d->Deactivate();
        }
        if (void* m = ptr<void>(g, 0x60)) vcall<void>(m, at<u8>(g, 0x25) ? 2 : 3);
        if (void* k = ptr<void>(g, 0x5c)) {
            if (at<u8>(g, 0x25)) {
                vcall<void>(k, 2);
                for (unsigned off = 0x78; off <= 0x84; ++off) at<u8>(g, off) = 0;  // the keys
            } else {
                vcall<void>(k, 3);
            }
        }
        if (void* j = ptr<void>(g, 0x64)) vcall<void>(j, at<u8>(g, 0x25) ? 2 : 3);
        return;
    }
    if (msg == 0x102) {  // WM_CHAR
        const u32 ch = wparam;
        if (u8* menu = ptr<u8>(g, 0x88))
            if (u8* item = ptr<u8>(menu, 0x50)) {
                if (!crt::stricmp(text(g, 0x11), ptr<char>(item, 0x1c))) game_name_entry_0x423c00(g, ch);
                if (!crt::stricmp(text(g, 0x30), ptr<char>(item, 0x1c))) game_chat_entry_0x423d00(g, ch);
            }
        for (unsigned i = 0; i < 0x1f; ++i) at<u8>(g, 0x29d + i) = at<u8>(g, 0x29e + i);  // rep movsb
        at<u8>(g, 0x2bc) = u8(ch);
        // PUE2's words (PT-BR has its own; docs/port/pue2.md). The settings are
        // read again for each unlock, as the original does.
        if (typed(g, 0x441af8)) {  // "norrkoping": every town ("Town: %s", the town's +0x154)
            for (u8* t = ptr<u8>(g, 0x1234); t; t = ptr<u8>(t, 0x110)) config_unlockf(settings(g), exe::str(0x441aec), ptr<char>(t, 0x154));
            message(g, 0x441ad8);
        } else if (typed(g, 0x441ad0)) {  // "toyota": every vehicle type ("Vehicle: %s", its +0x14)
            for (u8* v = ptr<u8>(g, 0x123c); v; v = ptr<u8>(v, 0x4)) config_unlockf(settings(g), exe::str(0x441ac4), ptr<char>(v, 0x14));
            message(g, 0x441aac);
        } else if (typed(g, 0x441aa0)) {  // "champion"
            config_unlockf(settings(g), exe::str(0x441a8c));  // "Championship: Easy"
            config_unlockf(settings(g), exe::str(0x441820));  // "Championship: Medium"
            config_unlockf(settings(g), exe::str(0x44180c));  // "Championship: Hard"
            message(g, 0x441a70);
        } else if (typed(g, 0x441a64)) {  // "globalfun"
            config_unlockf(settings(g), exe::str(0x441a50));  // "Gamemode: Express"
            config_unlockf(settings(g), exe::str(0x4417f8));  // "Gamemode: Stuntrace"
            config_unlockf(settings(g), exe::str(0x4417e4));  // "Gamemode: Hotgoods"
            message(g, 0x441a38);
        } else if (typed(g, 0x441a30)) {  // "statoil": the local car's fuel (+0x1128) 100, not in mode 2
            u8* car = ptr<u8>(g, 0x12c8);
            if (at<u32>(g, 0x294) == 2 || !car) return;
            at<u32>(car, 0x1128) = 0x42c80000;  // 100.0
            message(g, 0x441a18);
        } else if (typed(g, 0x441a08)) {  // "grandtheftauto": the aerial view toggled
            at<u8>(g, 0x1296) = !at<u8>(g, 0x1296);
            message(g, at<u8>(g, 0x1296) ? 0x4419f0 : 0x4419e0);
        } else if (typed(g, 0x4419d4)) {  // "aftonbladet": the map (the local car's +0x160), not in mode 2
            u8* car = ptr<u8>(g, 0x12c8);
            if (at<u32>(g, 0x294) == 2 || !car) return;
            at<u8>(car, 0x160) = 1;
            message(g, 0x4419c8);
        } else if (typed(g, 0x4419bc)) {  // "showpoints"
            at<u8>(g, 0x12a8) = !at<u8>(g, 0x12a8);
            message(g, at<u8>(g, 0x12a8) ? 0x441998 : 0x441974);
        } else if (typed(g, 0x441968)) {  // "showlines"
            at<u8>(g, 0x12a9) = !at<u8>(g, 0x12a9);
            message(g, at<u8>(g, 0x12a9) ? 0x441954 : 0x441940);
        } else if (typed(g, 0x441934)) {  // "prototype": the hidden cars
            at<u8>(g, 0x12aa) = 1;
            message(g, 0x441918);
        } else if (typed(g, 0x44190c)) {  // "atlantis": the hidden towns
            at<u8>(g, 0x12ab) = 1;
            message(g, 0x4418f0);
        } else {
            return;
        }
        at<i64>(g, 0x1100) = 300000;  // the message for 3 s
        fn_0x409350(ptr<void>(g, 0x164c), 0, 0);
        return;
    }
    if (msg == 0x104) {  // WM_SYSKEYDOWN: Alt+Enter toggles fullscreen
        if (wparam == 0xd && (lparam & 0x20000000)) {
            const int32_t w = at<int32_t>(g, 0x3c), h = at<int32_t>(g, 0x40);
            at<u8>(g, 0x38) = !at<u8>(g, 0x38);
            game_set_mode_0x41b4a0(g, w, h);
        }
        return;
    }
    for (unsigned off : Words<0x60u, 0x5cu, 0x64u>::v)  // mouse, keyboard, joystick
        if (void* d = ptr<void>(g, off)) vcall<void>(d, 5, wnd, msg, wparam, lparam);
}

// ---- 0x414020: the log, the console's lines -----------------------------------------
void game_log_line_0x414020(void* g, const char* text) {
    if (void* oldest = ptr<void>(g, 0x6fc)) crt::free(oldest);
    for (unsigned off = 0x6fc; off != 0x300; off -= 4) at<u32>(g, off) = at<u32>(g, off - 4);  // 0xff words
    const i64 t = at<i64>(g, 0x10d8);  // _alldiv, _allrem: signed
    char line[0x400];
    // 0x441b04 "%02d%:%02d:%02d:%02d %s" as msvcrt prints it.
    crt::sprintf(line, "%02d:%02d:%02d:%02d %s", int32_t(t / 360000000 % 24), int32_t(t / 6000000 % 24),
                 int32_t(t / 100000 % 60), int32_t(t / 1000 % 100), text);
    set_ptr(g, 0x300, crt::strdup(line));
}

// ---- 0x423c00, 0x423d00: the text entries ---------------------------------------------
namespace startup_detail {
// The switch of both (characters 0..0x1b by table, the rest the default):
// 0 nothing, 1 backspace, 2 return, 3 the character added.
constexpr u8 kNameKind[0x1c] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 3, 3, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2};  // 0x423ce0
constexpr u8 kAddressKind[0x1c] = {2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 2, 3, 3, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2};  // 0x423d9c
inline u8 kind(const u8* table, char ch) {
    const int32_t c = int8_t(ch);  // movsx; above 0x1b (unsigned) is the default
    return u32(c) > 0x1b ? 3 : table[c];
}
}  // namespace startup_detail

void game_name_entry_0x423c00(Game* g, u32 wch) {
    char buf[0x100] = {};
    if (!at<u8>(g, 0x29c)) crt::strcpy(buf, player_name_0x42b2a0(ptr<void>(g, 0x12c4)));
    at<u8>(g, 0x29c) = 0;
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
    player_set_name(ptr<void>(g, 0x12c4), buf);  // 0x42b430
}

void game_chat_entry_0x423d00(Game* g, u32 wch) {
    const char ch = char(wch);
    char* s = &at<char>(g, 0x1080);
    switch (kind(kAddressKind, ch)) {
        case 1:
            if (const u32 n = crt::strlen(s)) s[n - 1] = 0;
            break;
        case 3:
            // fcomp 150 (0x43c99c); and ax, 0x4100: added unless wider than 150.
            if (!(X(gtfont_string_width(ptr<GtFont>(g, 0x162c), s)) > X(150.0f))) {
                const u32 n = crt::strlen(s);
                s[n] = ch, s[n + 1] = 0;
            }
            break;
        default:
            break;
    }
}

// ---- 0x414130: the message pump -------------------------------------------------------
bool message_pump_0x414130() {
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

// ---- 0x42b700, 0x42b770: the dialog and window procedures ------------------------------
long PUX_STDCALL dialog_proc_0x42b700(void*, u32 msg, u32 wparam, u32) {
    if (msg == 0x111) {  // WM_COMMAND
        switch ((wparam & 0xffff) - 2) {
            case 0: sys::post_quit(0); break;  // Cancel
            case 1: sys::post_quit(4); break;  // gtSoftware (PUE2's 4; PT-BR's 6)
            case 2: sys::post_quit(2); break;  // gtDirect3D
            case 4: sys::post_quit(1); break;  // gt3DFX (PUE2 has no gtDirect3D2 button, as PUE1)
            default: break;
        }
    }
    return 0;
}

long PUX_STDCALL window_proc_0x42b770(void* wnd, u32 msg, u32 wparam, u32 lparam) {
    if (msg == 0x10) {  // WM_CLOSE
        sys::post_quit(0);
        return 1;
    }
    if (Game* g = global_game()) game_window_message_0x413a30(g, wnd, msg, wparam, lparam);
    return sys::def_window_proc(wnd, msg, wparam, lparam);
}

// ---- 0x42b7c0: WinMain ---------------------------------------------------------------
int PUX_STDCALL win_main_0x42b7c0(void* instance, void*, const char* cmdline, int show) {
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
    if (!crt::strstr(cmd, exe::str(0x4424bc))) {  // "-driver": the renderer dialog
        if (void* dlg = sys::create_dialog(instance, nt && int32_t(ver.major) < 5 ? 0x66 : 0x65, dialog_proc_0x42b700)) {
            sys::show_window(dlg, 5);
            sys::update_window(dlg);
            sys::Msg m;
            while (sys::get_message(&m)) {
                sys::translate_message(&m);
                sys::dispatch_message(&m);
            }
            sys::destroy_window(dlg);
            u32 name;
            switch (m.wparam) {  // PUE2's buttons (PT-BR's: 6 software, 5 OpenGL, 2 Direct3D, 3 Direct3D2)
                case 1: name = 0x44242c; break;  // gt3DFX
                case 4: name = 0x442420; break;  // gtSoftware
                case 3: name = 0x442440; break;  // gtOpenGL
                case 2: name = 0x442434; break;  // gtDirect3D
                default: return 0;               // cancelled
            }
            crt::strcat(cmd, exe::str(0x4424b0));  // " -driver "
            crt::strcat(cmd, exe::str(name));
        }
    }
    if (sys::get_drive_type(nullptr) == 5) {  // DRIVE_CDROM
        crt::strcat(cmd, exe::str(0x4424a8));  // " -cdrun"
        if (nt) crt::strcat(cmd, exe::str(0x442498));  // " -disablemusic"
    }
    if (nt && int32_t(ver.major) < 5) crt::strcat(cmd, exe::str(0x442488));  // " -stdkeyboard"
    sys::set_env(exe::str(0x442470), exe::str(0x442484));  // FX_GLIDE_NO_SPLASH=1
    crt::srand(u32(sys::time()));
    sys::WndClassEx wc;
    wc.size = 0x30;
    wc.style = 3;  // CS_HREDRAW | CS_VREDRAW
    wc.proc = window_proc_0x42b770;
    wc.cls_extra = 0;
    wc.wnd_extra = 0;
    wc.instance = instance;
    wc.icon = sys::load_icon(nullptr, 0x7f00);  // IDI_APPLICATION
    wc.cursor = sys::load_cursor(nullptr, 0x7f00);  // IDC_ARROW
    wc.background = reinterpret_cast<void*>(static_cast<decltype(sizeof 0)>(0xc));  // (HBRUSH)0xc
    wc.menu = nullptr;
    wc.class_name = exe::str(0x44245c);  // "PickupExpressClass"
    wc.icon_small = sys::load_icon(nullptr, 0x7f00);
    sys::register_class(&wc);
    // A 512 x 384 client area: SM_CYSIZEFRAME (0x21) and SM_CYCAPTION (4).
    const int frame = sys::get_system_metrics(0x21);
    const int h = sys::get_system_metrics(4) + 2 * frame + 0x180;
    const int w = 2 * sys::get_system_metrics(0x21) + 0x200;
    void* wnd = sys::create_window(0, exe::str(0x44245c), exe::str(0x44244c), 0x06c00000, int(0x80000000), int(0x80000000), w, h,
                                   nullptr, nullptr, instance, nullptr);  // "Pickup Express", CW_USEDEFAULT
    if (wnd) {
        sys::show_window(wnd, show);
        sys::update_window(wnd);
        void* p = ::operator new(kGameSize);
        set_global_game(p ? game_ctor_0x411930(static_cast<Game*>(p), instance, wnd, cmd) : nullptr);
        if (game_init_0x412160(global_game())) {
            while (message_pump_0x414130()) {
                frame_tick<X>(global_game());
                frame_render_0x4141a0<X>(global_game());
            }
        }
        if (Game* g = global_game()) {
            game_dtor_0x412120(g);
            ::operator delete(g);
        }
        set_global_game(nullptr);
        sys::destroy_window(wnd);
    }
    sys::unregister_class(exe::str(0x44245c), instance);
    return 0;
}

#ifndef PUX_SUBST
int game_main(const char* cmdline, int show) { return win_main_0x42b7c0(sys::arena_handle(), nullptr, cmdline, show); }
#endif

}  // namespace pux::pue2::game
