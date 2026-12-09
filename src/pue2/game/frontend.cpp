// The frontend screens (frontend.h): the state-1 render (0x416850), the
// state-2 screens (0x417410) and their drawing helpers (0x427180..0x428550).
#include "game/frontend.h"

#include <stdarg.h>

#include "game/frame.h"
#include "game/game.h"
#include "game/settings.h"

#ifdef PUX_SUBST
extern "C" char* __cdecl _itoa(int, char*, int);
#endif

namespace pux::pue2::game {

namespace fe {

using u64 = uint64_t;

inline GtDevice* dev(Game* g) { return ptr<GtDevice>(g, game::kDevice); }
inline GtFont* font(Game* g, unsigned off) { return ptr<GtFont>(g, off); }
// The texture of a GtTextureReference held at off (0 for none).
inline GtTexture* tex(void* o, unsigned off) { return ptr<GtTextureReference>(o, off)->GetTexture(); }
inline char* lang(Game* g, u32 id) { return lang_get_0x411850(ptr<void>(g, game::kLang), id); }
// _ftol (0x43b3e0): truncation; the callers keep the low word.
template <class X>
inline int32_t ftol(X v) {
    return static_cast<int32_t>(static_cast<i64>(v));
}
// fild dword; fstp dword.
inline float fi(int32_t v) { return static_cast<float>(v); }
// fabs.
template <class X>
inline X xabs(X v) {
    return v < X(0) ? -v : v;
}
inline float f(Game* g, unsigned off) { return at<float>(g, off); }
// The panel rectangle (+0xe4 x, +0xe8 y, +0xec w, +0xf0 h) as the clip window:
// SetClipWindow(x, y, x + w, y + h).
inline void clip_panel(Game* g) {
    const float y1 = f(g, 0xdc) + f(g, 0xe4);  // fld; fadd; fstp: one rounding, as float
    const float x1 = f(g, 0xd8) + f(g, 0xe0);
    dev(g)->SetClipWindow(f(g, 0xd8), f(g, 0xdc), x1, y1);
}
// 0x40ec10 takes the format's arguments (leaf.h has the va_list form).
inline bool is_locked(void* settings, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const bool r = config_is_locked_0x40ec10(settings, fmt, ap);
    va_end(ap);
    return r;
}
// (game time / 100) % 1000 < 500: the first half of each second (the
// blinking texts; _alldiv 0x43b4b0, _allrem 0x43b3f0, signed).
inline bool first_half(Game* g) { return at<i64>(g, 0x10d8) / 100 % 1000 < 500; }
// The time limit (0x43c878: five i64 tick counts by the index +0x116c); in a
// Thunder Race (mode 3) a quarter plus 30 s, down to a multiple of 30 s.
inline i64 time_limit(Game* g) {
    i64 t = exe::ref<i64>(0x43c878 + 8 * at<u32>(g, 0x1164));
    if (at<int32_t>(g, game::kMode) == 3) {
        t = (t >> 2) + 3000000;  // _allshr 0x43b5d0
        t -= t % 3000000;        // _allrem
    }
    return t;
}
#ifdef PUX_SUBST
inline char* itoa(int v, char* buf, int radix) { return ::_itoa(v, buf, radix); }
#else
// msvcrt's _itoa: radix 10 signed, other radixes the unsigned value.
inline char* itoa(int v, char* buf, int radix) {
    char tmp[36];
    unsigned u = (radix == 10 && v < 0) ? 0u - unsigned(v) : unsigned(v);
    int n = 0;
    do {
        const unsigned d = u % unsigned(radix);
        tmp[n++] = char(d < 10 ? '0' + d : 'a' + d - 10);
        u /= unsigned(radix);
    } while (u);
    char* o = buf;
    if (radix == 10 && v < 0) *o++ = '-';
    while (n) *o++ = tmp[--n];
    *o = 0;
    return buf;
}
#endif

}  // namespace fe

using namespace fe;

// ---- the drawing helpers (0x427180..0x428550) --------------------------------------

template <class X>
void frontend_header_0x427180(Game* g) {
    GtTextureReference* a = ptr<GtTextureReference>(g, 0x117c);
    if (!a || !at<u32>(g, 0x1180) || !at<u32>(g, 0x1184)) return;
    const float y = fi(ftol(X(f(g, 0x54))));
    dev(g)->Blit(a->GetTexture(), 0.0f, y, 0.0f, 0.0f, 256.0f, 215.0f, false);
    dev(g)->Blit(tex(g, 0x1180), 256.0f, y, 0.0f, 0.0f, 256.0f, 215.0f, false);
    dev(g)->Blit(tex(g, 0x1184), 512.0f, y, 0.0f, 0.0f, 128.0f, 215.0f, false);
}

namespace fe {
// The badge of a player at the bottom right corner of its portrait box.
template <class X>
void badge(Game* g, GtTexture* t, u8* r) {
    const float w = fi(t->GetOriginalWidth(0));
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t y = ftol((X(at<float>(r, 0xc)) + X(at<float>(r, 0x4))) - X(h) * X(0.5f));
    const int32_t x = ftol((X(at<float>(r, 0x0)) + X(at<float>(r, 0x8))) - X(w) * X(0.5f));
    dev(g)->Blit(t, fi(x), fi(y), false);
}
// A text centred on a box's centre x at its y (both truncated).
template <class X>
void centred_name(Game* g, u8* box, char* s) {
    const float cx = F(X(at<float>(box, 0x8)) * X(0.5f) + X(at<float>(box, 0x0)));
    const X x = X(cx) - X(gtfont_string_width(font(g, 0x162c), s)) * X(0.5f);
    const int32_t yi = ftol(X(at<float>(box, 0x4)));
    const int32_t xi = ftol(x);
    font(g, 0x162c)->Print(fi(xi), fi(yi), s);
}
}  // namespace fe

template <class X>
void frontend_players_0x427260(Game* g) {
    u8* r = &at<u8>(g, 0xf8);
    for (u8* p = ptr<u8>(g, 0x1224); p; p = ptr<u8>(p, 0x4), r += 0x30) {
        GtTexture* t;
        if (ptr<u8>(p, 0x3c) && (t = tex(ptr<u8>(p, 0x3c), 0x18)) != nullptr) {
            const float w = fi(t->GetOriginalWidth(0));
            const int32_t h = t->GetOriginalHeight(0);
            const float px = F((X(at<float>(r, 0x8)) * X(0.5f) + X(at<float>(r, 0x0))) - X(w) * X(0.5f));
            const float py = F((X(at<float>(r, 0xc)) * X(0.5f) + X(at<float>(r, 0x4))) - X(h) * X(0.5f));
            if (player_is_local_0x42b1e0(p))
                dev(g)->Fill(CcColorInt{0x2f7fffbfu}, at<float>(r, 0x0), at<float>(r, 0x4), at<float>(r, 0x8), at<float>(r, 0xc),
                             GT_ALPHA_BLEND, false);
            else if (!at<u8>(p, 0x18))
                dev(g)->Fill(CcColorInt{0x2fff7f7fu}, at<float>(r, 0x0), at<float>(r, 0x4), at<float>(r, 0x8), at<float>(r, 0xc),
                             GT_ALPHA_BLEND, false);
            const int32_t yi = ftol(X(py));
            const int32_t xi = ftol(X(px));
            dev(g)->Blit(t, fi(xi), fi(yi), false);
        }
        if (at<u8>(p, 0x18)) {
            if (GtTexture* b = tex(g, 0x11c0)) badge<X>(g, b, r);
        } else if (at<u8>(p, 0x1a)) {
            if (GtTexture* b = tex(g, 0x11b4)) badge<X>(g, b, r);
        }
        centred_name<X>(g, r + 0x10, player_name_0x42b2a0(p));
        centred_name<X>(g, r + 0x20, player_vehicle_name_0x42b2d0(p));
    }
}

template <class X>
void frontend_time_limit_0x4275e0(Game* g) {
    const i64 t = time_limit(g);
    const float x = F(X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8)));
    const float y = F(X(f(g, 0xf4)) + X(f(g, 0xec)));
    GtFont* fo = font(g, 0x162c);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_END;
    const int32_t lo = static_cast<int32_t>(static_cast<u32>(t));  // imul of the low word
    const int32_t sec = lo / 100000 % 60;
    const int32_t min = lo / 6000000 % 24;
    char* s = lang(g, at<int32_t>(g, game::kMode) == 3 ? 0x45 : 0x44);
    font(g, 0x162c)->Printf(x, y, xstr(0x441e80), s, min, sec);  // "%s: %02d:%02d"
}

template <class X>
void frontend_name_entry_0x427720(Game* g) {
    const float w = F(X(gtfont_string_width(font(g, 0x1634), player_name_0x42b2a0(ptr<u8>(g, 0x12c4)))));
    const X h = X(gtfont_string_height(font(g, 0x1634), player_name_0x42b2a0(ptr<u8>(g, 0x12c4))));
    const float x = F((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f));
    const float y = F((X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc))) - h * X(0.5f));
    if (first_half(g)) {
        char* s = player_name_0x42b2a0(ptr<u8>(g, 0x12c4));
        const int32_t yi = ftol(X(y));
        const int32_t xi = ftol(X(x));
        font(g, 0x1634)->Print(fi(xi), fi(yi), s);
    } else {
        char* s = player_name_0x42b2a0(ptr<u8>(g, 0x12c4));
        const int32_t yi = ftol(X(y));
        const int32_t xi = ftol(X(x));
        font(g, 0x1634)->Printf(fi(xi), fi(yi), xstr(0x441e30), s);  // "%s_"
    }
}

namespace fe {
// A texture centred in the panel, moved right by off (truncated).
template <class X>
void panel_image(Game* g, GtTexture* t, float off) {
    const float w = fi(t->GetOriginalWidth(0));
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t y = ftol((X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc))) - X(h) * X(0.5f));
    const int32_t x = ftol(((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f)) + X(off));
    dev(g)->Blit(t, fi(x), fi(y), false);
}
// "Link" texts: font +0x1650 centred, blinking (white, then half
// transparent), at the panel's top right.
inline void blink_text(Game* g, u32 id) {
    GtFont* fo = font(g, 0x1630);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_START;
    const u32 c = first_half(g) ? 0xffffffffu : 0x7fffffffu;
    font(g, 0x1630)->SetColor(CcColorInt{c});
    char* s = lang(g, id);
    const float y = f(g, 0xdc) + 5.0f;  // 0x43c580
    const float x = F(pux::cc::Real(f(g, 0xd8)) + pux::cc::Real(f(g, 0xe0)) - pux::cc::Real(50.0f));  // 0x43c820
    font(g, 0x1630)->Print(x, y, s);
}
}  // namespace fe

template <class X>
void frontend_character_panel_0x427880(Game* g) {
    u8* c = ptr<u8>(ptr<u8>(g, 0x12c4), 0x3c);
    if (!c) return;
    const float off = F(X(f(g, 0x1268)) * X(300.0f));  // 0x43c974
    clip_panel(g);
    if (GtTexture* t = tex(c, 0x1c)) panel_image<X>(g, t, off);
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_sponsor_panel_0x4287d0(Game* g) {
    u8* s = ptr<u8>(g, 0x12e4);
    if (!s) return;
    const float off = F(X(f(g, 0x127c)) * X(300.0f));
    clip_panel(g);
    if (GtTexture* t = tex(ptr<u8>(g, 0x12e4), 0x18)) panel_image<X>(g, t, off);
    if (at<u32>(ptr<u8>(g, 0x12e4), 0x10)) blink_text(g, 0x82);
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_vehicle_panel_0x4279b0(Game* g) {
    u8* v = ptr<u8>(ptr<u8>(g, 0x12c4), 0x40);
    if (!v) return;
    const float off = F(X(f(g, 0x126c)) * X(2000.0f));  // 0x43c9b0
    clip_panel(g);
    GtTexture* const pic = tex(v, 0x28);
    GtTexture* const folder = tex(v, 0x30);
    GtTexture* const logo = tex(v, 0x2c);
    GtTexture* const locked_img = tex(g, 0x11bc);
    GtTexture* const bar_bg = tex(g, 0x11f0);
    GtTexture* const bar = tex(g, 0x11f4);
    GtTexture* const cap = tex(g, 0x11d0);
    const bool locked = is_locked(ptr<void>(g, game::kSettings), exe::str(0x441ac4), ptr<char>(v, 0x14));  // "Vehicle: %s"
    const bool loaded = vehicletype_loaded_0x4313d0(v);
    // the alpha 255 - |slide| x 1275 (0x43c56c, 0x43c9a8), its low byte
    auto fade = [&]() { return u8(ftol(X(255.0f) - xabs(X(f(g, 0x126c))) * X(1275.0f))); };
    GtTexture* t = pic;
    if (!t) t = tex(g, 0x11f8);
    if (t) {
        const float w = fi(t->GetOriginalWidth(0));
        const int32_t h = t->GetOriginalHeight(0);
        const float x = F(((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f)) + X(off));
        const X y = (X(f(g, 0xe4)) * X(0.35f) + X(f(g, 0xdc))) - X(h) * X(0.5f);  // 0x43c9ac
        u8 alpha = fade();
        if (!loaded || locked) alpha = u8(alpha >> 1);
        const u32 c = (u32(alpha) << 24) | 0xffffffu;
        const int32_t yi = ftol(y);
        const int32_t xi = ftol(X(x));
        dev(g)->Blit(t, fi(xi), fi(yi), CcColorInt{c}, false);
    }
    if (logo) {
        const float w = fi(logo->GetOriginalWidth(0));
        const int32_t h = logo->GetOriginalHeight(0);
        const u32 c = (u32(fade()) << 24) | 0xffffffu;
        const int32_t y = ftol((X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc))) - X(h) * X(0.5f));
        const int32_t x = ftol(((X(f(g, 0xd8)) + X(f(g, 0xe0))) - X(w)) + X(off) * X(0.1f));  // 0x43c5c8
        dev(g)->Blit(logo, fi(x), fi(y), CcColorInt{c}, false);
    }
    if (cap) {
        const int32_t n = at<int32_t>(v, 0x48);  // the package capacity
        for (int32_t i = 0; i < n; ++i) {
            const float w = fi(cap->GetOriginalWidth(0));
            cap->GetOriginalHeight(0);
            const int32_t a = ftol((X(0.25f) - xabs(X(f(g, 0x126c)))) * X(4.0f) * X(255.0f));  // 0x43c9a4, 0x43c520
            const u32 c = (u32(a) << 24) | 0xffffffu;
            const float y = F(X(f(g, 0xdc)) + X(28.0f));  // 0x43c9a0
            const float x = F(X(i) * X(w) + X(f(g, 0xd8)));
            dev(g)->Blit(cap, x, y, CcColorInt{c}, false);
        }
    }
    if (folder) dev(g)->Blit(folder, f(g, 0xd8), f(g, 0xdc), false);
    if (at<u8>(v, vtype::kVideo) && loaded) blink_text(g, 0x59);
    if (bar_bg) {
        dev(g)->Blit(bar_bg, 340.0f, 363.0f, false);
        dev(g)->Blit(bar_bg, 340.0f, 393.0f, false);
        dev(g)->Blit(bar_bg, 340.0f, 423.0f, false);
        dev(g)->Blit(bar_bg, 340.0f, 453.0f, false);
    }
    if (bar) {
        // The four handling numbers (+0x4c..+0x58, 0..5) as bars: the widths
        // of the steps kept on the stack; the index (number x the fade) is
        // not checked (the original reads its stack around them).
        const float scale = F(X(1.0f) - xabs(X(f(g, 0x126c))) * X(5.0f));  // 0x43c548, 0x43c580
        const float widths[6] = {45.0f, 74.0f, 103.0f, 132.0f, 161.0f, 190.0f};
        const float ys[4] = {363.0f, 393.0f, 423.0f, 453.0f};
        for (unsigned k = 0; k < 4; ++k) {
            const int32_t i = ftol(X(at<u32>(v, 0x4c + 4 * k)) * X(scale));  // fild qword (the dword, 0)
            dev(g)->Blit(bar, 340.0f, ys[k], 0.0f, 0.0f, widths[i], 9.0f, false);
        }
    }
    for (u32 k = 0; k < 4; ++k) {
        font(g, 0x162c)->SetColor(CcColorInt{0xff000000u});
        char* s = lang(g, 0x3c + k);
        font(g, 0x162c)->Print(342.0f, 348.0f + 30.0f * float(k), s);  // 348, 378, 408, 438
    }
    if (locked) {
        if (locked_img) {
            const float w = fi(locked_img->GetOriginalWidth(0));
            const int32_t h = locked_img->GetOriginalHeight(0);
            const int32_t y = ftol((X(f(g, 0xe4)) * X(0.25f) + X(f(g, 0xdc))) - X(h) * X(0.25f));
            const int32_t x = ftol((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f));
            dev(g)->Blit(locked_img, fi(x), fi(y), false);
        }
    } else if (!loaded) {
        GtFont* fo = font(g, 0x162c);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        char* s = lang(g, 0x6c);
        const float y = F(X(f(g, 0xe4)) * X(0.25f) + X(f(g, 0xdc)));
        const float x = F(X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8)));
        font(g, 0x162c)->Print(x, y, s);
    }
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_town_panel_0x4281c0(Game* g) {
    u8* t = ptr<u8>(g, game::kTown);
    if (!t) return;
    const float off = F(X(f(g, 0x1270)) * X(300.0f));  // 0x43c974
    const bool locked = is_locked(ptr<void>(g, game::kSettings), exe::str(0x441aec), ptr<char>(t, 0x154));  // "Town: %s"
    {
        const float y1 = f(g, 0xdc) + f(g, 0xe4);
        const float x1 = f(g, 0xe0) + f(g, 0xd8);
        dev(g)->SetClipWindow(f(g, 0xd8), f(g, 0xdc), x1, y1);
    }
    if (GtTexture* p = tex(t, 0x178)) {
        const float w = fi(p->GetOriginalWidth(0));
        const int32_t h = p->GetOriginalHeight(0);
        const float x = F(((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f)) + X(off));
        const X y = (X(f(g, 0xe4)) * X(0.4f) + X(f(g, 0xdc))) - X(h) * X(0.5f);  // 0x43c940
        const int32_t yi = ftol(y);
        const int32_t xi = ftol(X(x));
        if (locked)
            dev(g)->Blit(p, fi(xi), fi(yi), CcColorInt{0xff7f7f7fu}, false);
        else
            dev(g)->Blit(p, fi(xi), fi(yi), false);
    } else {
        const float x = F((X(f(g, 0xe0)) * X(0.5f) + X(off)) + X(f(g, 0xd8)));
        const float y = F(X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc)));
        GtFont* fo = font(g, 0x162c);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        font(g, 0x162c)->Print(x, y, ptr<char>(t, 0x14c));
    }
    if (GtTexture* p = tex(t, 0x180)) {
        const float w = fi(p->GetOriginalWidth(0));
        const int32_t h = p->GetOriginalHeight(0);
        u32 c = locked ? 0xff7f7f7fu : 0xffffffffu;
        const X x = ((X(f(g, 0xe0)) * X(0.94f) + X(f(g, 0xd8))) - X(w)) - X(off);  // 0x43c9b8
        const X y = (X(f(g, 0xe4)) * X(0.85f) + X(f(g, 0xdc))) - X(h);             // 0x43c9b4
        const u8 a = u8(ftol(X(255.0f) - xabs(X(f(g, 0x1270))) * X(1275.0f)));
        c = (c & 0xffffffu) | (u32(a) << 24);
        const int32_t yi = ftol(y);
        const int32_t xi = ftol(x);
        dev(g)->Blit(p, fi(xi), fi(yi), CcColorInt{c}, false);
    }
    if (locked)
        if (GtTexture* l = tex(g, 0x11bc)) panel_image<X>(g, l, off);
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_times_0x428550(Game* g) {
    const i64 t = time_limit(g);
    const int32_t lo = static_cast<int32_t>(static_cast<u32>(t));
    const int32_t min = lo / 6000000 % 24;
    const int32_t sec = lo / 100000 % 60;
    GtFont* fo = font(g, 0x1634);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_CENTRE;
    const u32 fmt = first_half(g) ? 0x440078 : 0x442354;  // "%02d:%02d", "%02d %02d"
    const float y = F(X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc)));
    const float x = F(X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8)));
    font(g, 0x1634)->Printf(x, y, xstr(fmt), min, sec);
}

// ---- the main menus (0x416850) -----------------------------------------------------

namespace fe {
// A number (_itoa) centred in the panel in font +0x1654.
template <class X>
void panel_number(Game* g, int32_t v) {
    char buf[0x14];
    itoa(v, buf, 10);
    const float w = F(X(gtfont_string_width(font(g, 0x1634), buf)));
    const X h = X(gtfont_string_height(font(g, 0x1634), buf));
    const float y = F((X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc))) - h * X(0.5f));
    const float x = F((X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8))) - X(w) * X(0.5f));
    font(g, 0x1634)->Print(x, y, buf);
}
// The "new" marks: drawn while a flag is set or for 5,000 ticks (50 ms)
// after a time stamp; the second image only within the time (and not
// checked for 0).
inline void new_mark(Game* g, unsigned flag, unsigned stamp, unsigned a, unsigned b, float x, float y) {
    auto recent = [&]() { return i64(u64(at<i64>(g, 0x10d8)) - u64(at<i64>(g, stamp))) < 5000; };
    if (!at<u8>(g, flag) && !recent()) return;
    if (GtTexture* t = tex(g, a)) dev(g)->Blit(t, x, y, false);
    GtTexture* t2 = tex(g, b);
    if (recent()) dev(g)->Blit(t2, x, y, false);
}
}  // namespace fe

template <class X>
void frontend_render_state1_0x416850(Game* g) {
    GtDevice* d;
    if (at<u32>(g, 0x1278)) {
        // The intro video (AVI +0x128c into the texture +0x1290 or the image
        // +0x1294; +0x12a0 i64 its time, -1: start; +0x1298 its sound).
        if ((at<u32>(g, 0x1288) & at<u32>(g, 0x128c)) == 0xffffffffu) {
            if (void* s = ptr<void>(g, 0x1284)) fn_0x409390(s, 1.0f, 1.0f, 0);
            at<u32>(g, 0x1288) = 0;
            at<u32>(g, 0x128c) = 0;
            dev(g)->Clear();
            dev(g)->Present();
            dev(g)->Clear();
        }
        GtTexture* t = tex(g, 0x127c);
        GtImage* img = ptr<GtImage>(g, 0x1280);
        bool shown = false;
        if (t) {
            if (fn_0x439d60(ptr<void>(g, 0x1278), ticks_to_seconds<X>(at<i64>(g, 0x1288)), t)) {
                t->NotifyUpdate();  // slot 3
                d = dev(g);
                d->BlitStretch(t, 0.0f, 0.0f, d->screen_w, d->screen_h, false);
                shown = true;
            }
        } else if (img) {
            if (fn_0x439d60(ptr<void>(g, 0x1278), ticks_to_seconds<X>(at<i64>(g, 0x1288)), img)) {
                const float cx = F(X(dev(g)->screen_w) * X(0.5f));
                const int32_t x = ftol(X(cx) - X(img->GetWidth(0)) * X(0.5f));
                const float cy = F(X(dev(g)->screen_h) * X(0.5f));
                const int32_t y = ftol(X(cy) - X(img->GetHeight(0)) * X(0.5f));
                dev(g)->WriteScreen(img, x, y);
                shown = true;
            }
        }
        if (shown) {
            dev(g)->Fill(CcColorInt{0}, 0.0f, 0.0f, 40.0f, 10.0f, GT_ALPHA_NONE, false);  // (0x416840)
            return;
        }
        if (!at<u8>(ptr<u8>(g, 0x1278), 0xc)) {  // not at its end yet
            sys::sleep(1);
            at<u8>(g, 0x27) = 1;
            return;
        }
        game_0x4286b0(g);  // (inlined: the video, its texture, image and sound freed)
        fn_0x4243e0(g, 2);  // the CD's track 2
    }
    dev(g)->WriteScreen(ptr<GtImage>(g, 0x1194), 0, 0);  // the background
    const u32 sub = at<u32>(g, frame::kSub);
    // (PT-BR shows its sponsor panel here in sub-state 1, while the sponsors' item is chosen.)
    if (sub == 3) {
        frontend_players_0x427260<X>(g);
        if (at<u32>(g, 0x298) == 3) {
            if (GtTexture* t = tex(g, 0x11d4)) {
                const float hw = F(X(t->GetOriginalWidth(0)) * X(0.5f));
                const X hh = X(t->GetOriginalHeight(0)) * X(0.5f);
                d = dev(g);
                const int32_t h = ftol(hh);
                const int32_t w = ftol(X(hw));
                const int32_t y = ftol((X(f(g, 0xf4)) * X(0.5f) + X(f(g, 0xec))) - hh * X(0.5f));
                const int32_t x = ftol((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - X(hw) * X(0.5f));
                d->BlitStretch(t, fi(x), fi(y), fi(w), fi(h), false);
            }
        } else {
            if (u8* town = ptr<u8>(g, game::kTown)) {
                if (GtTexture* t = tex(town, 0x17c)) {
                    const float w = fi(t->GetOriginalWidth(0));
                    const int32_t h = t->GetOriginalHeight(0);
                    const int32_t y = ftol((X(f(g, 0xf4)) * X(0.5f) + X(f(g, 0xec))) - X(h) * X(0.5f));
                    const int32_t x = ftol((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - X(w) * X(0.5f));
                    dev(g)->Blit(t, fi(x), fi(y), false);
                }
            }
            if (at<int32_t>(g, game::kMode) == 2) {
                const float x = F(X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8)));
                GtFont* fo = font(g, 0x162c);
                const float y = F(X(f(g, 0xf4)) + X(f(g, 0xec)));
                fo->halign = GTFONTALIGN_CENTRE;
                fo->valign = GTFONTALIGN_END;
                char* s = lang(g, 0x4f);
                font(g, 0x162c)->Printf(x, y, xstr(0x441bb4), s, at<int32_t>(g, 0x1170));  // "%s: %d" (laps)
            } else {
                frontend_time_limit_0x4275e0<X>(g);
            }
        }
        void* const m = ptr<void>(g, game::kMenu);
        void* const sel = ptr<void>(m, menu::kSel);
        void* const i11 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x11), false);
        void* const i12 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x12), false);
        void* const i13 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x13), false);
        void* const i14 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x14), false);
        void* const i19 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x19), false);
        void* i15 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x15), false);
        void* const i17 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x17), false);
        if (!i15) i15 = menuitem_find_0x429390(ptr<void>(g, game::kMenu), lang(g, 0x16), false);
        if (sel) {
            if (sel == i11)
                frontend_name_entry_0x427720<X>(g);
            else if (sel == i12)
                frontend_character_panel_0x427880<X>(g);
            else if (sel == i13)
                frontend_vehicle_panel_0x4279b0<X>(g);
            else if (sel == i14)
                frontend_town_panel_0x4281c0<X>(g);
            else if (sel == i15)
                frontend_times_0x428550<X>(g);
            else if (sel == i17)
                panel_number<X>(g, at<int32_t>(g, 0x1170));  // laps
            else if (sel == i19)
                panel_number<X>(g, at<int32_t>(g, 0x1168));
        }
    } else if (sub == 2) {
        if (!at<u32>(g, game::kServers)) {
            const float w = F(X(gtfont_string_width(font(g, 0x1634), lang(g, 0x23))));
            const X h = X(gtfont_string_height(font(g, 0x1634), lang(g, 0x23)));
            d = dev(g);
            const X a = X(d->screen_w) * X(0.5f) - X(w) * X(0.5f);
            const X b = X(d->screen_h) * X(0.5f) - h * X(0.5f);
            d->Fill(CcColorInt{0x7f000000u}, F(a - X(2.0f)), F(b - X(2.0f)), F(X(w) + X(4.0f)), F(h + X(4.0f)), GT_ALPHA_BLEND,
                    false);  // 0x43c758, 0x43c520
            GtFont* fo = font(g, 0x1634);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_CENTRE;
            d = dev(g);
            char* s = lang(g, 0x23);
            const float y = F(X(d->screen_h) * X(0.5f));
            const float x = F(X(d->screen_w) * X(0.5f));
            font(g, 0x1634)->Print(x, y, s);
        }
    }
    if (void* m = ptr<void>(g, game::kMenu)) menu_draw_0x428a40<X>(m, f(g, 0xc8), f(g, 0xcc), f(g, 0xd0), f(g, 0xd4));
    // PUE2 only: on the main menu (the menu shown +0x88 is the main one +0x8c, its chosen
    // item's +0xc that menu), the picture +0x119c (Menu\DarkInfo.gti) in the bottom right corner.
    {
        u8* m = ptr<u8>(g, game::kMenu);
        if (m == ptr<u8>(g, 0x8c)) {
            u8* sel = ptr<u8>(m, menu::kSel);
            if (sel && ptr<u8>(sel, 0xc) == m) {
                if (GtImage* img = ptr<GtImage>(g, 0x119c)) {
                    d = dev(g);
                    const int32_t y = ftol(X(d->screen_h) - X(img->GetHeight(0)));  // fild; fsubr [device +0x18]
                    d = dev(g);
                    const int32_t x = ftol(X(d->screen_w) - X(img->GetWidth(0)));
                    dev(g)->WriteScreen(img, x, y);
                }
            }
        }
    }
    new_mark(g, 0x1603, 0x1608, 0x11fc, 0x120c, -2.0f, 248.0f);
    new_mark(g, 0x1604, 0x1610, 0x1200, 0x1210, -2.0f, 300.0f);
    new_mark(g, 0x1605, 0x1618, 0x1204, 0x1214, 425.0f, 180.0f);
    new_mark(g, 0x1606, 0x1620, 0x1208, 0x1218, 476.0f, 180.0f);
    frontend_header_0x427180<X>(g);
}

// ---- the screens between races (0x417410) ------------------------------------------

namespace fe {
// A player's loading percent (+0x20), below 0 as 0 (fcomp; test ah, 5; jp).
inline float percent(u8* p) {
    const float v = at<float>(p, 0x20);
    return v < 0.0f ? 0.0f : v;
}
// The loading bars of the players without +0x18 (cases 1 and 3): a black
// box, then per player a bar (the local player's in another colour) of its
// percent of w, its name and percent ("%s (%d%%)" in network mode 2, else
// "%d%%"), and the image +0x11b4 at the bar's end (case 1: only while the
// window is active, +0x25).
template <class X>
void loading_bars(Game* g, float w, float row, bool when_active) {
    int32_t n = 0;
    for (u8* p = ptr<u8>(g, frame::kDrivers); p; p = ptr<u8>(p, 0x4))
        if (!at<u8>(p, 0x18)) ++n;
    dev(g)->Fill(CcColorInt{0}, 255.0f, 250.0f, w, F(X(n) * X(row)), GT_ALPHA_NONE, false);
    int32_t i = 0;
    for (u8* p = ptr<u8>(g, frame::kDrivers); p; p = ptr<u8>(p, 0x4)) {
        if (at<u8>(p, 0x18)) continue;
        const u32 c = p == ptr<u8>(g, 0x12c4) ? 0xff2e4851u : 0xff324538u;
        const float y = F(X(i) * X(row) + X(250.0f));  // 0x43c95c
        dev(g)->Fill(CcColorInt{c}, 255.0f, y, F(X(percent(p)) * X(w) * X(0.01f)), 16.0f, GT_ALPHA_BLEND, false);  // 0x43c51c
        GtFont* fo = font(g, 0x162c);
        fo->halign = GTFONTALIGN_START;
        fo->valign = GTFONTALIGN_CENTRE;
        const int32_t pc = ftol(X(percent(p)));
        if (at<u32>(g, 0x298) == 2)
            font(g, 0x162c)->Printf(258.0f, F(X(y) + X(8.0f)), xstr(0x441bfc), player_name_0x42b2a0(p), pc);  // "%s (%d%%)"
        else
            font(g, 0x162c)->Printf(258.0f, F(X(y) + X(8.0f)), xstr(0x441bf4), pc);  // "%d%%"
        if (!when_active || at<u8>(g, 0x25)) dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a8), 0xff, ftol(X(y) + X(16.0f)));
        ++i;
    }
}
// "Press a key" (string 0x4a) at the bottom right, blinking.
template <class X>
void continue_prompt(Game* g) {
    char* s = lang(g, 0x4a);
    const float x = F(X(dev(g)->screen_w) - X(gtfont_string_width(font(g, 0x1634), s)));  // PUE2: flush right (PT-BR: width + 20)
    font(g, 0x1634)->SetColor(CcColorInt{first_half(g) ? 0xffffffffu : 0x7f7f7f7fu});
    font(g, 0x1634)->Print(x, 400.0f, s);
}
// A ranking's portrait, name and character name at row y.
template <class X>
void ranking_row(Game* g, u8* p, float y) {
    if (u8* c = ptr<u8>(p, 0x3c)) dev(g)->Blit(tex(c, 0x14), 20.0f, F(X(y) - X(16.0f)), false);
    GtFont* fo = font(g, 0x1634);
    fo->halign = GTFONTALIGN_START;
    fo->valign = GTFONTALIGN_CENTRE;
    font(g, 0x1634)->Printf(90.0f, y, player_name_0x42b2a0(p));  // (the name as the format)
    fo->halign = GTFONTALIGN_START;
    fo->valign = GTFONTALIGN_CENTRE;
    font(g, 0x1634)->Printf(320.0f, y, player_vehicle_name_0x42b2d0(p));
}
// The credits' background: an 11 x 11 grid of quads over the screen, each
// corner moved by sin / cos of the time and of sqrt(column + row), shaded
// by the size of the move, drawn with texture +0x11d8 through a clipping
// rectangle on the device (two triangles a quad).
template <class X>
void credits_grid(Game* g) {
    using Fp = pux::cc::Fpu<X>;
    GtDevice* d = dev(g);
    d->Clear();
    GtBatchMaterial mat;
    mat.gouraud = 1;
    mat.alpha = GT_ALPHA_BLEND;
    mat.texture = tex(g, 0x11cc);
    mat.unknown_c = 0;
    dev(g)->Begin(&mat, 2, 3);
    CcPolyVertex va, vb, vc, vd;
    const u8 has_uv = static_cast<GtTexture*>(mat.texture) != nullptr;
    CcPolyVertex* const all[4] = {&va, &vb, &vc, &vd};
    for (CcPolyVertex* v : all) {
        v->gt.gouraud = 1;
        v->gt.has_uv = has_uv;
        v->gt.alpha = 0;
        v->gt.projected = 0;
        v->gt.rhw = 1.0f;
        v->gt.z = 0.0f;
        v->gt.a = 1.0f;
    }
    d = dev(g);
    // (on the original's stack; static here, inside the native arena window,
    // as the clipping rectangle keeps a 32-bit pointer to it)
    static CcClipWnd wnd;
    wnd.x0 = d->clip_x0;
    wnd.y0 = d->clip_y0;
    wnd.x1 = d->clip_x1;
    wnd.y1 = d->clip_y1;
    CcClippingRect clip(nullptr);
    clip.SetRect(&wnd);
    const float norm = F(Fp::sqrt(X(50.0)));  // 0x43c948 (a double)
    clip.next = dev(g);
    // A corner: (sin, cos) of the times plus sqrt(k) times 25 (0x43c570), and
    // the shade (0.5 when the x move is positive, else -0.25) x sqrt(|dx| +
    // |dy|) / sqrt(50), plus 0.5 as its grey.
    struct Move {
        float dx;
        X dy, shade;
    };
    auto move = [&](X k, X t5, X t4) {
        Move m;
        const X r = Fp::sqrt(k);
        m.dx = F(Fp::trig_mul(X(25.0f), Fp::sin_t(t5 + r)));
        m.dy = Fp::trig_mul(X(25.0f), Fp::cos_t(r + t4));
        const X q = m.dx > 0.0f ? X(0.5f) : X(-0.25f);  // 0x43c524, 0x43c944
        m.shade = q * Fp::sqrt(xabs(m.dy) + xabs(X(m.dx))) / X(norm);
        return m;
    };
    auto put = [&](CcPolyVertex& v, const Move& m, X x, X y, float sw, float sh) {
        v.gt.sx = F(X(m.dx) + x);
        v.gt.sy = F(m.dy + y);
        const float grey = F(m.shade + X(0.5f));
        v.gt.r = grey;
        v.gt.g = grey;
        v.gt.b = grey;
        v.gt.u = F(x / X(sw));
        v.gt.v = F(y / X(sh));
    };
    float row = 0.0f;  // j - 1
    int32_t j = 1;
    do {
        const float rowm1 = fi(j - 2);
        const float rowp1 = fi(j);
        float col = 0.0f;  // i - 1
        int32_t i = 1;
        do {
            const float sw = dev(g)->screen_w, sh = dev(g)->screen_h;
            const X x0 = X(i - 2) * X(sw) * X(0.1f);  // 0x43c5c8
            const X x1 = X(sw) * X(0.1f) + x0;
            const X y0 = X(rowm1) * X(sh) * X(0.1f);
            const float y1 = F(X(sh) * X(0.1f) + y0);
            const X t5 = X(at<float>(g, 0x10e8)) * X(5.0f);  // 0x43c580
            const float t5f = F(t5);
            const X t4 = X(at<float>(g, 0x10e8)) * X(4.0f);  // 0x43c520
            const float t4f = F(t4);
            put(va, move(X(col) + X(row), t5, t4), x0, y0, sw, sh);
            put(vb, move(X(row) + X(i), X(t5f), X(t4f)), x1, y0, sw, sh);
            put(vc, move(X(rowp1) + X(i), X(t5f), X(t4f)), x1, X(y1), sw, sh);
            put(vd, move(X(rowp1) + X(col), X(t5f), X(t4f)), x0, X(y1), sw, sh);
            clip.CcClippingRect::ProcessPoly(va, vb, vc, 0);
            clip.CcClippingRect::ProcessPoly(va, vc, vd, 0);
            ++i;
            col = fi(i - 1);
        } while (col <= 10.0f);  // 0x43c55c (test ah, 0x41; jnp: below or equal)
        ++j;
        row = fi(j - 1);
    } while (row <= 10.0f);
    dev(g)->End();
}
}  // namespace fe

template <class X>
void frontend_render_state2_0x417410(Game* g) {
    using Fp = pux::cc::Fpu<X>;
    GtDevice* d;
    switch (at<u32>(g, frame::kSub2)) {
    case 1:  // loading
    case 3: {
        const bool c1 = at<u32>(g, frame::kSub2) == 1;
        const float w = F(X(dev(g)->screen_w) - X(255.0f));  // 0x43c56c
        const float row = F(X(ptr<GtImage>(g, 0x11a8)->GetHeight(0)) + X(16.0f));  // 0x43c550
        if (c1 && at<u32>(g, game::kMode) == 4) {
            // the attract demo's town: one bar, the first player's
            dev(g)->Fill(CcColorInt{0}, 255.0f, 250.0f, w, row, GT_ALPHA_NONE, false);
            u8* p = ptr<u8>(g, frame::kDrivers);
            dev(g)->Fill(CcColorInt{0xff2e4851u}, 255.0f, 250.0f, F(X(percent(p)) * X(w) * X(0.01f)), 16.0f, GT_ALPHA_BLEND, false);
            GtFont* fo = font(g, 0x162c);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            const int32_t pc = ftol(X(percent(p)));
            font(g, 0x162c)->Printf(258.0f, 258.0f, xstr(0x441bfc), player_name_0x42b2a0(p), pc);  // "%s (%d%%)"
            dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a8), 0xff, 0x10a);
            return;
        }
        loading_bars<X>(g, w, row, c1);
        return;
    }
    case 2: {  // the town's picture and "press a key"
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a4), 0, 0xd3);
        if (tex(ptr<u8>(g, game::kTown), 0x178)) dev(g)->Blit(tex(ptr<u8>(g, game::kTown), 0x178), 26.0f, 234.0f, false);
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_START;
        fo->valign = GTFONTALIGN_CENTRE;
        font(g, 0x1634)->SetColor(CcColorInt{first_half(g) ? 0xffffffffu : 0x7fffffffu});
        font(g, 0x1634)->Print(26.0f, 225.0f, lang(g, 0x4a));
        return;
    }
    case 4: {  // connecting
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x1194), 0, 0);
        const float x = F(X(f(g, 0xe0)) * X(0.5f) + X(f(g, 0xd8)));
        const float y = F(X(f(g, 0xe4)) * X(0.5f) + X(f(g, 0xdc)));
        GtFont* fo = font(g, 0x1628);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        const i64 left = i64(fe::u64(at<i64>(g, 0x10f0)) - fe::u64(at<i64>(g, 0x10d8)) + 500000u);
        const int32_t secs = ftol(X(left) * X(1e-5));  // fmul qword 0x43c540
        font(g, 0x1628)->Printf(x, y, xstr(0x441be0), secs);  // "Connecting (%d)..."
        frontend_header_0x427180<X>(g);
        return;
    }
    case 5: {  // a Delivery Express's results
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a0), 0, 0);
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        {
            char* s = lang(g, 0x4c);
            font(g, 0x1634)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
        }
        GtTexture* const star = tex(g, 0x11b8);
        int32_t i = 0;
        for (u8* p = game_rank_0x41ba80(g); p; p = ptr<u8>(p, 0xc), ++i) {
            const float y = F(X(i) * X(34.0f) + X(117.0f));  // 0x43c558, 0x43c954
            ranking_row<X>(g, p, y);
            int32_t n = at<int32_t>(p, 0x54);
            if (n && star) {
                const int32_t h = star->GetOriginalHeight(0);
                dev(g)->Blit(star, 500.0f, F(X(y) - X(h) * X(0.5f)), false);
            }
            const int32_t most = static_cast<int32_t>((at<i64>(g, 0x1140) - 100000) / 999);
            if (n > most) n = most;
            if (n < 0) n = 0;
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1634)->Printf(570.0f, y, xstr(0x440084), n);  // "%d"
        }
        if (at<i64>(g, 0x1140) > 600000) continue_prompt<X>(g);
        return;
    }
    case 6: {  // a race's results (by money in Delivery Express, else by +0x48)
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x1198), 0, 0);
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        {
            char* s = lang(g, 0x4d);
            font(g, 0x1634)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
        }
        u8* p = at<int32_t>(g, game::kMode) == 1 ? game_rank_0x41ba80(g) : game_rank_0x41bb10(g);
        for (int32_t i = 0; p; p = ptr<u8>(p, 0xc), ++i) {
            const float y = F(X(i) * X(34.0f) + X(117.0f));
            ranking_row<X>(g, p, y);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            const int32_t mode = at<int32_t>(g, game::kMode);
            const int32_t v = at<int32_t>(p, 0x48);
            if (mode == 1)
                font(g, 0x1634)->Printf(520.0f, y, xstr(0x440084), ftol(X(at<float>(p, 0x4c))));  // money
            else if (mode == 3)
                font(g, 0x1634)->Printf(520.0f, y, xstr(0x440078), v / 6000000 % 24, v / 100000 % 60);  // "%02d:%02d"
            else if (mode == 2)
                font(g, 0x1634)->Printf(500.0f, y, xstr(0x4400f0), v / 6000000 % 24, v / 100000 % 60, v / 1000 % 100);
        }
        continue_prompt<X>(g);
        return;
    }
    case 7: {  // the records (a records table of PickupExpress.cfg)
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x1198), 0, 0);
        float top = 100.0f;
        u8* rec;
        char buf[0x40];  // (the original's: the last 0x40 bytes of its locals)
        if (at<u32>(g, 0x298) == 0) {
            const u32 mode = at<u32>(g, game::kMode);
            if (mode == 0) {  // championship: the level's name (0x441628, 0x2c apart)
                auto level = [&]() { return exe::ptr<char>(0x441628 + 0x2c * at<u32>(g, 0x12b8)); };
                char* s;
                if (crt::stricmp(level(), exe::str(0x441bd8)) == 0)  // "easy"
                    s = lang(g, 0x2d);
                else if (crt::stricmp(level(), exe::str(0x441bd0)) == 0)  // "medium"
                    s = lang(g, 0x2e);
                else if (crt::stricmp(level(), exe::str(0x441bc8)) == 0)  // "hard"
                    s = lang(g, 0x2f);
                else
                    s = lang(g, 0x20);
                crt::strcpy(buf, s);
                rec = static_cast<u8*>(config_record_0x40ec80(ptr<void>(g, game::kSettings), level(), 0xffffffffu));
            } else if (mode == 1) {
                const int32_t lo = static_cast<int32_t>(exe::ref<u32>(0x43c878 + 8 * at<u32>(g, 0x12bc)));
                crt::sprintf(buf, exe::str(0x440088), ptr<char>(ptr<u8>(g, 0x12b4), 0x14c), lo / 6000000 % 24,
                             lo / 100000 % 60);  // "%s (%02d:%02d)"
                rec = static_cast<u8*>(config_record_0x40ec80(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, 0x12b4), 0x14c), u32(lo)));
            } else {
                char* town = ptr<char>(ptr<u8>(g, 0x12b4), 0x14c);
                char* laps = lang(g, 0x4f);
                crt::sprintf(buf, exe::str(0x441bbc), town, at<int32_t>(g, 0x12c0), laps);  // "%s (%d %s)"
                rec = static_cast<u8*>(config_record_0x40ec80(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, 0x12b4), 0x14c), at<u32>(g, 0x12c0)));
            }
            GtFont* fo = font(g, 0x1634);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            font(g, 0x1634)->Printf(F(X(dev(g)->mode_w) * X(0.5f)), 55.0f, buf);  // (the title as the format)
            top = 110.0f;
        } else {  // after a network race: the table it changed
            GtFont* fo = font(g, 0x1634);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            const bool on = at<i64>(g, 0x10d8) / 100 % 500 < 250;
            font(g, 0x1634)->SetColor(CcColorInt{on ? 0xffffffffu : 0x7f7f7f7fu});
            char* s = lang(g, 0x4b);
            font(g, 0x1634)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
            const u32 mode = at<u32>(g, game::kMode);
            if (mode == 0)
                rec = static_cast<u8*>(config_record_0x40ec80(ptr<void>(g, game::kSettings), ptr<char>(g, 0x121c), 0xffffffffu));
            else if (mode == 1)
                rec = static_cast<u8*>(config_record_0x40ec80(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, game::kTown), 0x14c),
                                                   exe::ref<u32>(0x43c878 + 8 * at<u32>(g, 0x1164))));
            else
                rec = static_cast<u8*>(
                    config_record_0x40ec80(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, game::kTown), 0x14c), at<u32>(g, 0x1170)));
        }
        // Six entries of 0x40: +0x00 (byte) new, +0x01 driver, +0x11
        // character, +0x21 car, +0x38 points, +0x3c time.
        u8* e = rec;
        for (int32_t i = 0; i < 6; ++i, e += 0x40) {
            const float y = F(X(i) * X(34.0f) + X(top) + X(17.0f));  // 0x43c950
            u8* c = ptr<u8>(g, 0x1238);  // the characters (next +0x00, name +0x0c)
            while (c && crt::stricmp(ptr<char>(c, 0xc), reinterpret_cast<char*>(e + 0x11)) != 0) c = ptr<u8>(c, 0x0);
            if (c) dev(g)->Blit(tex(c, 0x14), 20.0f, F(X(y) - X(16.0f)), false);
            u32 colour = 0xffffffffu;
            if (at<u32>(g, 0x298) && e[0]) {
                auto s = Fp::sin_t(X(at<float>(g, 0x10e8)));
                const u8 a = u8(ftol(Fp::trig_mul(X(255.0f), xabs(s))));  // 0x43c56c
                colour = (colour & 0xffffffu) | (u32(a) << 24);
            }
            font(g, 0x1634)->SetColor(CcColorInt{colour});
            GtFont* fo = font(g, 0x1634);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1634)->Printf(90.0f, y, reinterpret_cast<char*>(e + 0x1));
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1634)->Printf(290.0f, y, reinterpret_cast<char*>(e + 0x21));
            const u32 mode = at<u32>(g, game::kMode);
            fo->valign = GTFONTALIGN_CENTRE;
            fo->halign = GTFONTALIGN_START;
            if (mode == 0 || mode == 1) {
                font(g, 0x1634)->Printf(490.0f, y, xstr(0x440084), at<int32_t>(e, 0x38));  // "%d"
            } else {
                const int32_t t = at<int32_t>(e, 0x3c);
                font(g, 0x1634)->Printf(480.0f, y, xstr(0x4400f0), t / 6000000 % 24, t / 100000 % 60, t / 1000 % 100);
            }
        }
        if (at<u32>(g, 0x298)) continue_prompt<X>(g);
        return;
    }
    case 8: {  // the championship won
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x1198), 0, 0);
        if (GtTexture* t = tex(g, 0x11d4)) {
            auto s = Fp::sin_t(X(at<float>(g, 0x10e8)));
            const float k = F(Fp::trig_mul(X(4.0f), xabs(s)));  // 0x43c520
            const float w = F(X(t->GetOriginalWidth(0)) * X(k));
            const float h = F(X(t->GetOriginalHeight(0)) * X(k));
            d = dev(g);
            const float y = F(X(d->screen_h) * X(0.5f) - X(h) * X(0.5f));
            const float x = F(X(d->screen_w) * X(0.5f) - X(w) * X(0.5f));
            d->BlitStretch(t, x, y, w, h, false);
        }
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        d = dev(g);
        char* s = lang(g, 0x22);
        font(g, 0x1634)->Printf(F(X(d->screen_w) * X(0.5f)), F(X(d->screen_h) * X(0.5f)), s);  // (as the format)
        continue_prompt<X>(g);
        return;
    }
    case 9: {  // the credits: the lines of 0x4428f8 (char*[256]) rising
        credits_grid<X>(g);
        int32_t i = 0;
        for (u8* e = exe::ptr<u8>(0x4428f8); at<u32>(e, 0); e += 4) {
            GtFont* fo = font(g, 0x1634);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            d = dev(g);
            char* line = ptr<char>(e, 0);
            const X t5 = X(at<float>(g, 0x10e8)) * X(5.0f);
            const float x =
                F(Fp::trig_mul(X(10.0f), Fp::sin_t(t5 + X(i) * X(0.3f))) + X(d->screen_w) * X(0.5f));  // 0x43c638, 0x43c55c
            const X t3 = X(at<float>(g, 0x10e8)) * X(3.0f);  // 0x43c574
            const X cy = Fp::trig_mul(X(10.0f), Fp::cos_t(t3 + X(i) * X(0.4f))) + X(d->screen_h);  // 0x43c940
            const float y = F((cy + X(i) * X(20.0f)) - X(at<float>(g, 0x58)));  // 0x43c710; +0x58 the scroll
            ++i;
            font(g, 0x1634)->Print(x, y, line);
        }
        if ((X(i) * X(20.0f) + X(dev(g)->screen_h)) - X(at<float>(g, 0x58)) < X(0.0f)) {
            // all gone above the top: back to the main menu
            obj_0x428c00(ptr<u8>(g, game::kMainMenu));
            at<u32>(g, frame::kSubRequest) = 1;
            at<u32>(g, frame::kRequest) = 1;
        }
        return;
    }
    // (PT-BR's 10, the help text, is not in PUE2: PT-BR's 11-15 are 10-14 here.)
    case 10:
    case 11:
    case 12: {
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x1198), 0, 0);
        d = dev(g);
        const X hh = X(d->screen_h) * X(0.5f), hw = X(d->screen_w) * X(0.5f);
        menu_draw_0x428a40<X>(ptr<void>(g, game::kMenu), F(hw - X(200.0f)), F(hh - X(100.0f)), F(X(200.0f) + hw),
                              F(hh + X(100.0f)));  // 0x43c960, 0x43c70c
        return;
    }
    case 13: {  // PUE2: string 0x77 over the menu (PT-BR's 14 draws no text, the menu at h / 2 + 10, w - 375 wide)
        if (GtImage* img = ptr<GtImage>(g, 0x11ac)) dev(g)->WriteScreen(img, 0, 0);
        char* s = lang(g, 0x77);
        const X th = X(gtfont_string_height(font(g, 0x1634), s));
        d = dev(g);
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        const float y0 = F((th + X(d->screen_h) * X(0.5f)) + X(10.0f));  // 0x43c55c
        d = dev(g);
        font(g, 0x1634)->Print(F(X(d->screen_w) * X(0.5f) - X(64.0f)), F(X(d->screen_h) * X(0.5f) + X(5.0f) - X(35.0f)), s);  // 0x43c968, 0x43c580, 0x43c96c
        d = dev(g);
        menu_draw_0x428a40<X>(ptr<void>(g, game::kMenu), 0.0f, y0, F(X(d->screen_w) - X(128.0f)), F(X(d->screen_h) - X(y0) - X(15.0f)));  // 0x43c964, 0x43c6bc
        return;
    }
    case 14: {
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11b0), 0, 0);
        char* s = lang(g, 0x7d);
        const X th = X(gtfont_string_height(font(g, 0x1634), s));
        d = dev(g);
        GtFont* fo = font(g, 0x1634);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        const float y0 = F((th + X(d->screen_h) * X(0.5f)) + X(10.0f));
        d = dev(g);
        font(g, 0x1634)->Print(F(X(d->screen_w) * X(0.5f)), F(X(d->screen_h) * X(0.5f) + X(5.0f)), s);  // PUE2: centred (PT-BR: - 180)
        d = dev(g);
        menu_draw_0x428a40<X>(ptr<void>(g, game::kMenu), 0.0f, y0, d->screen_w, F(X(d->screen_h) - X(y0)));  // PUE2: the full width (PT-BR: - 360)
        return;
    }
    default: return;
    }
}

#define PUX_FRONTEND_INSTANCES(X)                              \
    template void frontend_header_0x427180<X>(Game*);           \
    template void frontend_players_0x427260<X>(Game*);          \
    template void frontend_time_limit_0x4275e0<X>(Game*);       \
    template void frontend_name_entry_0x427720<X>(Game*);       \
    template void frontend_character_panel_0x427880<X>(Game*);  \
    template void frontend_sponsor_panel_0x4287d0<X>(Game*);    \
    template void frontend_vehicle_panel_0x4279b0<X>(Game*);    \
    template void frontend_town_panel_0x4281c0<X>(Game*);       \
    template void frontend_times_0x428550<X>(Game*);            \
    template void frontend_render_state1_0x416850<X>(Game*);    \
    template void frontend_render_state2_0x417410<X>(Game*);
PUX_FRONTEND_INSTANCES(pux::cc::Real)

}  // namespace pux::pue2::game
