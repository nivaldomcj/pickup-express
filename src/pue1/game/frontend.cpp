// The frontend screens (frontend.h): the state-1 render (0x416cc0), the
// state-2 screens (0x417960) and their drawing helpers (0x4272e0..0x428780).
#include "game/frontend.h"

#include <stdarg.h>

#include "game/frame.h"
#include "game/game.h"
#include "game/settings.h"

#ifdef PUX_SUBST
extern "C" char* __cdecl _itoa(int, char*, int);
#endif

namespace pux::pue1::game {

namespace fe {

using u64 = uint64_t;

inline GtDevice* dev(Game* g) { return ptr<GtDevice>(g, game::kDevice); }
inline GtFont* font(Game* g, unsigned off) { return ptr<GtFont>(g, off); }
// The texture of a GtTextureReference held at off (0 for none).
inline GtTexture* tex(void* o, unsigned off) { return ptr<GtTextureReference>(o, off)->GetTexture(); }
inline char* lang(Game* g, u32 id) { return lang_get_0x411de0(ptr<void>(g, game::kLang), id); }
// _ftol (0x43b960): truncation; the callers keep the low word.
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
    const float y1 = f(g, 0xe8) + f(g, 0xf0);  // fld; fadd; fstp: one rounding, as float
    const float x1 = f(g, 0xe4) + f(g, 0xec);
    dev(g)->SetClipWindow(f(g, 0xe4), f(g, 0xe8), x1, y1);
}
// 0x40ef50 takes the format's arguments (leaf.h has the va_list form).
inline bool is_locked(void* settings, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const bool r = config_is_locked_0x40ef50(settings, fmt, ap);
    va_end(ap);
    return r;
}
// (game time / 100) % 1000 < 500: the first half of each second (the
// blinking texts; _alldiv 0x43ba30, _allrem 0x43b970, signed).
inline bool first_half(Game* g) { return at<i64>(g, 0x10e0) / 100 % 1000 < 500; }
// The time limit (0x43c860: five i64 tick counts by the index +0x116c); in a
// Thunder Race (mode 3) a quarter plus 30 s, down to a multiple of 30 s.
inline i64 time_limit(Game* g) {
    i64 t = exe::ref<i64>(0x43c860 + 8 * at<u32>(g, 0x116c));
    if (at<int32_t>(g, game::kMode) == 3) {
        t = (t >> 2) + 3000000;  // _allshr 0x43bb50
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

// ---- the drawing helpers (0x4272e0..0x428780) --------------------------------------

template <class X>
void frontend_header_0x4272e0(Game* g) {
    GtTextureReference* a = ptr<GtTextureReference>(g, 0x1184);
    if (!a || !at<u32>(g, 0x1188) || !at<u32>(g, 0x118c)) return;
    const float y = fi(ftol(X(f(g, 0x60))));
    dev(g)->Blit(a->GetTexture(), 0.0f, y, 0.0f, 0.0f, 256.0f, 215.0f, false);
    dev(g)->Blit(tex(g, 0x1188), 256.0f, y, 0.0f, 0.0f, 256.0f, 215.0f, false);
    dev(g)->Blit(tex(g, 0x118c), 512.0f, y, 0.0f, 0.0f, 128.0f, 215.0f, false);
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
    const X x = X(cx) - X(gtfont_string_width(font(g, 0x163c), s)) * X(0.5f);
    const int32_t yi = ftol(X(at<float>(box, 0x4)));
    const int32_t xi = ftol(x);
    font(g, 0x163c)->Print(fi(xi), fi(yi), s);
}
}  // namespace fe

template <class X>
void frontend_players_0x427490(Game* g) {
    u8* r = &at<u8>(g, 0x104);
    for (u8* p = ptr<u8>(g, 0x1228); p; p = ptr<u8>(p, 0x4), r += 0x30) {
        GtTexture* t;
        if (ptr<u8>(p, 0x3c) && (t = tex(ptr<u8>(p, 0x3c), 0x18)) != nullptr) {
            const float w = fi(t->GetOriginalWidth(0));
            const int32_t h = t->GetOriginalHeight(0);
            const float px = F((X(at<float>(r, 0x8)) * X(0.5f) + X(at<float>(r, 0x0))) - X(w) * X(0.5f));
            const float py = F((X(at<float>(r, 0xc)) * X(0.5f) + X(at<float>(r, 0x4))) - X(h) * X(0.5f));
            if (player_is_local_0x42b430(p))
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
            if (GtTexture* b = tex(g, 0x11c4)) badge<X>(g, b, r);
        } else if (at<u8>(p, 0x1a)) {
            if (GtTexture* b = tex(g, 0x11b8)) badge<X>(g, b, r);
        }
        centred_name<X>(g, r + 0x10, player_name_0x42b4f0(p));
        centred_name<X>(g, r + 0x20, player_vehicle_name_0x42b520(p));
    }
}

template <class X>
void frontend_time_limit_0x427800(Game* g) {
    const i64 t = time_limit(g);
    const float x = F(X(f(g, 0xfc)) * X(0.5f) + X(f(g, 0xf4)));
    const float y = F(X(f(g, 0x100)) + X(f(g, 0xf8)));
    GtFont* fo = font(g, 0x163c);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_END;
    const int32_t lo = static_cast<int32_t>(static_cast<u32>(t));  // imul of the low word
    const int32_t sec = lo / 100000 % 60;
    const int32_t min = lo / 6000000 % 24;
    char* s = lang(g, at<int32_t>(g, game::kMode) == 3 ? 0x45 : 0x44);  // PUE1 ids (PT-BR 0x47, 0x46)
    font(g, 0x163c)->Printf(x, y, xstr(0x441d3c), s, min, sec);  // "%s: %02d:%02d"
}

template <class X>
void frontend_name_entry_0x427940(Game* g) {
    const float w = F(X(gtfont_string_width(font(g, 0x1644), player_name_0x42b4f0(ptr<u8>(g, 0x12d0)))));
    const X h = X(gtfont_string_height(font(g, 0x1644), player_name_0x42b4f0(ptr<u8>(g, 0x12d0))));
    const float x = F((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f));
    const float y = F((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - h * X(0.5f));
    if (first_half(g)) {
        char* s = player_name_0x42b4f0(ptr<u8>(g, 0x12d0));
        const int32_t yi = ftol(X(y));
        const int32_t xi = ftol(X(x));
        font(g, 0x1644)->Print(fi(xi), fi(yi), s);
    } else {
        char* s = player_name_0x42b4f0(ptr<u8>(g, 0x12d0));
        const int32_t yi = ftol(X(y));
        const int32_t xi = ftol(X(x));
        font(g, 0x1644)->Printf(fi(xi), fi(yi), xstr(0x441cec), s);  // "%s_"
    }
}

namespace fe {
// A texture centred in the panel, moved right by off (truncated).
template <class X>
void panel_image(Game* g, GtTexture* t, float off) {
    const float w = fi(t->GetOriginalWidth(0));
    const int32_t h = t->GetOriginalHeight(0);
    const int32_t y = ftol((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - X(h) * X(0.5f));
    const int32_t x = ftol(((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f)) + X(off));
    dev(g)->Blit(t, fi(x), fi(y), false);
}
// "Link" texts: font +0x1650 centred, blinking (white, then half
// transparent), at the panel's top right.
inline void blink_text(Game* g, u32 id) {
    GtFont* fo = font(g, 0x1640);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_START;
    const u32 c = first_half(g) ? 0xffffffffu : 0x7fffffffu;
    font(g, 0x1640)->SetColor(CcColorInt{c});
    char* s = lang(g, id);
    const float y = f(g, 0xe8) + 5.0f;  // 0x43c568
    const float x = F(pux::cc::Real(f(g, 0xe4)) + pux::cc::Real(f(g, 0xec)) - pux::cc::Real(50.0f));  // 0x43c808
    font(g, 0x1640)->Print(x, y, s);
}
}  // namespace fe

template <class X>
void frontend_character_panel_0x427a90(Game* g) {
    u8* c = ptr<u8>(ptr<u8>(g, 0x12d0), 0x3c);
    if (!c) return;
    const float off = F(X(f(g, 0x126c)) * X(300.0f));  // 0x43c958
    clip_panel(g);
    if (GtTexture* t = tex(c, 0x1c)) panel_image<X>(g, t, off);
    dev(g)->ResetClipWindow();
}

// (PUE1 has no sponsors: no counterpart of PT-BR 0x4287d0, the sponsor panel)

template <class X>
void frontend_vehicle_panel_0x427bd0(Game* g) {
    u8* v = ptr<u8>(ptr<u8>(g, 0x12d0), 0x40);
    if (!v) return;
    const float off = F(X(f(g, 0x1270)) * X(2000.0f));  // 0x43c998
    clip_panel(g);
    GtTexture* const pic = tex(v, 0x28);
    GtTexture* const folder = tex(v, 0x30);
    GtTexture* const logo = tex(v, 0x2c);
    GtTexture* const locked_img = tex(g, 0x11c0);
    GtTexture* const bar_bg = tex(g, 0x11f4);
    GtTexture* const bar = tex(g, 0x11f8);
    GtTexture* const cap = tex(g, 0x11d4);
    const bool locked = is_locked(ptr<void>(g, game::kSettings), exe::str(0x4419c8), ptr<char>(v, 0x14));  // "Vehicle: %s"
    const bool loaded = vehicletype_loaded_0x431510(v);
    // the alpha 255 - |slide| x 1275 (0x43c554, 0x43c990), its low byte
    auto fade = [&]() { return u8(ftol(X(255.0f) - xabs(X(f(g, 0x1270))) * X(1275.0f))); };
    GtTexture* t = pic;
    if (!t) t = tex(g, 0x11fc);
    if (t) {
        const float w = fi(t->GetOriginalWidth(0));
        const int32_t h = t->GetOriginalHeight(0);
        const float x = F(((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f)) + X(off));
        const X y = (X(f(g, 0xf0)) * X(0.35f) + X(f(g, 0xe8))) - X(h) * X(0.5f);  // 0x43c994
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
        const int32_t y = ftol((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - X(h) * X(0.5f));
        const int32_t x = ftol(((X(f(g, 0xe4)) + X(f(g, 0xec))) - X(w)) + X(off) * X(0.1f));  // 0x43c5b0
        dev(g)->Blit(logo, fi(x), fi(y), CcColorInt{c}, false);
    }
    if (cap) {
        const int32_t n = at<int32_t>(v, 0x48);  // the package capacity
        for (int32_t i = 0; i < n; ++i) {
            const float w = fi(cap->GetOriginalWidth(0));
            cap->GetOriginalHeight(0);
            const int32_t a = ftol((X(0.25f) - xabs(X(f(g, 0x1270)))) * X(4.0f) * X(255.0f));  // 0x43c98c, 0x43c508
            const u32 c = (u32(a) << 24) | 0xffffffu;
            const float y = F(X(f(g, 0xe8)) + X(28.0f));  // 0x43c988
            const float x = F(X(i) * X(w) + X(f(g, 0xe4)));
            dev(g)->Blit(cap, x, y, CcColorInt{c}, false);
        }
    }
    if (folder) dev(g)->Blit(folder, f(g, 0xe4), f(g, 0xe8), false);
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
        const float scale = F(X(1.0f) - xabs(X(f(g, 0x1270))) * X(5.0f));  // 0x43c530, 0x43c568
        const float widths[6] = {45.0f, 74.0f, 103.0f, 132.0f, 161.0f, 190.0f};
        const float ys[4] = {363.0f, 393.0f, 423.0f, 453.0f};
        for (unsigned k = 0; k < 4; ++k) {
            const int32_t i = ftol(X(at<u32>(v, 0x4c + 4 * k)) * X(scale));  // fild qword (the dword, 0)
            dev(g)->Blit(bar, 340.0f, ys[k], 0.0f, 0.0f, widths[i], 9.0f, false);
        }
    }
    for (u32 k = 0; k < 4; ++k) {
        font(g, 0x163c)->SetColor(CcColorInt{0xff000000u});
        char* s = lang(g, 0x3c + k);  // PUE1: STRING_CARSPEED.. (PT-BR 0x3e)
        font(g, 0x163c)->Print(342.0f, 348.0f + 30.0f * float(k), s);  // 348, 378, 408, 438
    }
    if (locked) {
        if (locked_img) {
            const float w = fi(locked_img->GetOriginalWidth(0));
            const int32_t h = locked_img->GetOriginalHeight(0);
            const int32_t y = ftol((X(f(g, 0xf0)) * X(0.25f) + X(f(g, 0xe8))) - X(h) * X(0.25f));
            const int32_t x = ftol((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f));
            dev(g)->Blit(locked_img, fi(x), fi(y), false);
        }
    } else if (!loaded) {
        GtFont* fo = font(g, 0x163c);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        char* s = lang(g, 0x6c);
        const float y = F(X(f(g, 0xf0)) * X(0.25f) + X(f(g, 0xe8)));
        const float x = F(X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4)));
        font(g, 0x163c)->Print(x, y, s);
    }
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_town_panel_0x4283e0(Game* g) {
    u8* t = ptr<u8>(g, game::kTown);
    if (!t) return;
    const float off = F(X(f(g, 0x1274)) * X(300.0f));  // 0x43c958
    const bool locked = is_locked(ptr<void>(g, game::kSettings), exe::str(0x4419f0), ptr<char>(t, 0x154));  // "Town: %s"
    {
        const float y1 = f(g, 0xe8) + f(g, 0xf0);
        const float x1 = f(g, 0xec) + f(g, 0xe4);
        dev(g)->SetClipWindow(f(g, 0xe4), f(g, 0xe8), x1, y1);
    }
    if (GtTexture* p = tex(t, 0x178)) {
        const float w = fi(p->GetOriginalWidth(0));
        const int32_t h = p->GetOriginalHeight(0);
        const float x = F(((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f)) + X(off));
        const X y = (X(f(g, 0xf0)) * X(0.4f) + X(f(g, 0xe8))) - X(h) * X(0.5f);  // 0x43c920
        const int32_t yi = ftol(y);
        const int32_t xi = ftol(X(x));
        if (locked)
            dev(g)->Blit(p, fi(xi), fi(yi), CcColorInt{0xff7f7f7fu}, false);
        else
            dev(g)->Blit(p, fi(xi), fi(yi), false);
    } else {
        const float x = F((X(f(g, 0xec)) * X(0.5f) + X(off)) + X(f(g, 0xe4)));
        const float y = F(X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8)));
        GtFont* fo = font(g, 0x163c);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        font(g, 0x163c)->Print(x, y, ptr<char>(t, 0x14c));
    }
    if (GtTexture* p = tex(t, 0x180)) {
        const float w = fi(p->GetOriginalWidth(0));
        const int32_t h = p->GetOriginalHeight(0);
        u32 c = locked ? 0xff7f7f7fu : 0xffffffffu;
        const X x = ((X(f(g, 0xec)) * X(0.94f) + X(f(g, 0xe4))) - X(w)) - X(off);  // 0x43c9a0
        const X y = (X(f(g, 0xf0)) * X(0.85f) + X(f(g, 0xe8))) - X(h);             // 0x43c99c
        const u8 a = u8(ftol(X(255.0f) - xabs(X(f(g, 0x1274))) * X(1275.0f)));
        c = (c & 0xffffffu) | (u32(a) << 24);
        const int32_t yi = ftol(y);
        const int32_t xi = ftol(x);
        dev(g)->Blit(p, fi(xi), fi(yi), CcColorInt{c}, false);
    }
    if (locked)
        if (GtTexture* l = tex(g, 0x11c0)) panel_image<X>(g, l, off);
    dev(g)->ResetClipWindow();
}

template <class X>
void frontend_times_0x428780(Game* g) {
    const i64 t = time_limit(g);
    const int32_t lo = static_cast<int32_t>(static_cast<u32>(t));
    const int32_t min = lo / 6000000 % 24;
    const int32_t sec = lo / 100000 % 60;
    GtFont* fo = font(g, 0x1644);
    fo->halign = GTFONTALIGN_CENTRE;
    fo->valign = GTFONTALIGN_CENTRE;
    const u32 fmt = first_half(g) ? 0x440078 : 0x4421cc;  // "%02d:%02d", "%02d %02d"
    const float y = F(X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8)));
    const float x = F(X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4)));
    font(g, 0x1644)->Printf(x, y, xstr(fmt), min, sec);
}

// ---- the main menus (0x416cc0) -----------------------------------------------------

namespace fe {
// A number (_itoa) centred in the panel in font +0x1654.
template <class X>
void panel_number(Game* g, int32_t v) {
    char buf[0x14];
    itoa(v, buf, 10);
    const float w = F(X(gtfont_string_width(font(g, 0x1644), buf)));
    const X h = X(gtfont_string_height(font(g, 0x1644), buf));
    const float y = F((X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8))) - h * X(0.5f));
    const float x = F((X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4))) - X(w) * X(0.5f));
    font(g, 0x1644)->Print(x, y, buf);
}
// The "new" marks: drawn while a flag is set or for 5,000 ticks (50 ms)
// after a time stamp; the second image only within the time (and not
// checked for 0).
inline void new_mark(Game* g, unsigned flag, unsigned stamp, unsigned a, unsigned b, float x, float y) {
    auto recent = [&]() { return i64(u64(at<i64>(g, 0x10e0)) - u64(at<i64>(g, stamp))) < 5000; };
    if (!at<u8>(g, flag) && !recent()) return;
    if (GtTexture* t = tex(g, a)) dev(g)->Blit(t, x, y, false);
    GtTexture* t2 = tex(g, b);
    if (recent()) dev(g)->Blit(t2, x, y, false);
}
}  // namespace fe

template <class X>
void frontend_render_state1_0x416cc0(Game* g) {
    GtDevice* d;
    if (at<u32>(g, 0x127c)) {
        // The intro video (+0x127c, into the texture +0x1280 or the image
        // +0x1284; +0x1290 i64 its time, -1: start; +0x1288 its sound).
        if ((at<u32>(g, 0x1290) & at<u32>(g, 0x1294)) == 0xffffffffu) {
            if (void* s = ptr<void>(g, 0x1288)) fn_0x409450(s, 1.0f, 1.0f, 0);
            at<u32>(g, 0x1290) = 0;
            at<u32>(g, 0x1294) = 0;
            dev(g)->Clear();
            dev(g)->Present();
            dev(g)->Clear();
        }
        GtTexture* t = tex(g, 0x1280);
        GtImage* img = ptr<GtImage>(g, 0x1284);
        bool shown = false;
        if (t) {
            if (fn_0x43a2d0(ptr<void>(g, 0x127c), ticks_to_seconds<X>(at<i64>(g, 0x1290)), t)) {
                t->NotifyUpdate();  // slot 3
                d = dev(g);
                d->BlitStretch(t, 0.0f, 0.0f, d->screen_w, d->screen_h, false);
                shown = true;
            }
        } else if (img) {
            if (fn_0x43a2d0(ptr<void>(g, 0x127c), ticks_to_seconds<X>(at<i64>(g, 0x1290)), img)) {
                const float cx = F(X(dev(g)->screen_w) * X(0.5f));
                const int32_t x = ftol(X(cx) - X(img->GetWidth(0)) * X(0.5f));
                const float cy = F(X(dev(g)->screen_h) * X(0.5f));
                const int32_t y = ftol(X(cy) - X(img->GetHeight(0)) * X(0.5f));
                dev(g)->WriteScreen(img, x, y);
                shown = true;
            }
        }
        if (shown) {
            dev(g)->Fill(CcColorInt{0}, 0.0f, 0.0f, 40.0f, 10.0f, GT_ALPHA_NONE, false);  // (0x416cb0)
            // PUE1 only: the video's time over that box, "%02d:%02d" (0x440078): seconds
            // (mod 60), hundredths (mod 100); _alldiv, _allrem: signed.
            const i64 vt = at<i64>(g, 0x1290);
            font(g, 0x1640)->Printf(1.0f, 1.0f, xstr(0x440078), int32_t(vt / 100000 % 60), int32_t(vt / 1000 % 100));
            return;
        }
        if (!at<u8>(ptr<u8>(g, 0x127c), 0xc)) {  // not at its end yet
            sys::sleep(1);
            at<u8>(g, 0x25) = 1;
            return;
        }
        game_0x4288e0(g);  // (inlined: the video, its texture, image and sound freed)
        fn_0x424670(g, 2);  // the CD's track 2
    }
    dev(g)->WriteScreen(ptr<GtImage>(g, 0x119c), 0, 0);  // the background
    const u32 sub = at<u32>(g, frame::kSub);
    if (sub == 3) {  // (PUE1 has no sponsors: no PT-BR sub-state 1 panel)
        frontend_players_0x427490<X>(g);
        if (at<u32>(g, 0x2a4) == 3) {
            if (GtTexture* t = tex(g, 0x11d8)) {
                const float hw = F(X(t->GetOriginalWidth(0)) * X(0.5f));
                const X hh = X(t->GetOriginalHeight(0)) * X(0.5f);
                d = dev(g);
                const int32_t h = ftol(hh);
                const int32_t w = ftol(X(hw));
                const int32_t y = ftol((X(f(g, 0x100)) * X(0.5f) + X(f(g, 0xf8))) - hh * X(0.5f));
                const int32_t x = ftol((X(f(g, 0xfc)) * X(0.5f) + X(f(g, 0xf4))) - X(hw) * X(0.5f));
                d->BlitStretch(t, fi(x), fi(y), fi(w), fi(h), false);
            }
        } else {
            if (u8* town = ptr<u8>(g, game::kTown)) {
                if (GtTexture* t = tex(town, 0x17c)) {
                    const float w = fi(t->GetOriginalWidth(0));
                    const int32_t h = t->GetOriginalHeight(0);
                    const int32_t y = ftol((X(f(g, 0x100)) * X(0.5f) + X(f(g, 0xf8))) - X(h) * X(0.5f));
                    const int32_t x = ftol((X(f(g, 0xfc)) * X(0.5f) + X(f(g, 0xf4))) - X(w) * X(0.5f));
                    dev(g)->Blit(t, fi(x), fi(y), false);
                }
            }
            if (at<int32_t>(g, game::kMode) == 2) {
                const float x = F(X(f(g, 0xfc)) * X(0.5f) + X(f(g, 0xf4)));
                GtFont* fo = font(g, 0x163c);
                const float y = F(X(f(g, 0x100)) + X(f(g, 0xf8)));
                fo->halign = GTFONTALIGN_CENTRE;
                fo->valign = GTFONTALIGN_END;
                char* s = lang(g, 0x4f);
                font(g, 0x163c)->Printf(x, y, xstr(0x441ab8), s, at<int32_t>(g, 0x1178));  // "%s: %d" (laps)
            } else {
                frontend_time_limit_0x427800<X>(g);
            }
        }
        void* const m = ptr<void>(g, game::kMenu);
        void* const sel = ptr<void>(m, menu::kSel);
        void* const i11 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x11), false);
        void* const i12 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x12), false);
        void* const i13 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x13), false);
        void* const i14 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x14), false);
        void* const i19 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x19), false);
        void* i15 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x15), false);
        void* const i17 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x17), false);
        if (!i15) i15 = menuitem_find_0x4295e0(ptr<void>(g, game::kMenu), lang(g, 0x16), false);
        if (sel) {
            if (sel == i11)
                frontend_name_entry_0x427940<X>(g);
            else if (sel == i12)
                frontend_character_panel_0x427a90<X>(g);
            else if (sel == i13)
                frontend_vehicle_panel_0x427bd0<X>(g);
            else if (sel == i14)
                frontend_town_panel_0x4283e0<X>(g);
            else if (sel == i15)
                frontend_times_0x428780<X>(g);
            else if (sel == i17)
                panel_number<X>(g, at<int32_t>(g, 0x1178));  // laps
            else if (sel == i19)
                panel_number<X>(g, at<int32_t>(g, 0x1170));
        }
    } else if (sub == 2) {
        if (!at<u32>(g, game::kServers)) {
            const float w = F(X(gtfont_string_width(font(g, 0x1644), lang(g, 0x23))));
            const X h = X(gtfont_string_height(font(g, 0x1644), lang(g, 0x23)));
            d = dev(g);
            const X a = X(d->screen_w) * X(0.5f) - X(w) * X(0.5f);
            const X b = X(d->screen_h) * X(0.5f) - h * X(0.5f);
            d->Fill(CcColorInt{0x7f000000u}, F(a - X(2.0f)), F(b - X(2.0f)), F(X(w) + X(4.0f)), F(h + X(4.0f)), GT_ALPHA_BLEND,
                    false);  // 0x43c740, 0x43c508
            GtFont* fo = font(g, 0x1644);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_CENTRE;
            d = dev(g);
            char* s = lang(g, 0x23);
            const float y = F(X(d->screen_h) * X(0.5f));
            const float x = F(X(d->screen_w) * X(0.5f));
            font(g, 0x1644)->Print(x, y, s);
        }
    }
    if (void* m = ptr<void>(g, game::kMenu)) menu_draw_0x428c60<X>(m, f(g, 0xd4), f(g, 0xd8), f(g, 0xdc), f(g, 0xe0));
    // PUE1 only (0x417634): on the root menu (+0x9c) with its own item selected, the
    // image +0x11a4 (Menu\DarkInfo) in the bottom-right corner.
    if (u8* m = ptr<u8>(g, game::kMenu); m && m == ptr<u8>(g, 0x9c)) {
        u8* sel = ptr<u8>(m, menu::kSel);
        if (sel && ptr<u8>(sel, 0xc) == m) {
            if (GtImage* im = ptr<GtImage>(g, 0x11a4)) {
                const int32_t y = ftol(X(dev(g)->screen_h) - X(im->GetHeight(0)));
                const int32_t x = ftol(X(dev(g)->screen_w) - X(im->GetWidth(0)));
                dev(g)->WriteScreen(im, x, y);
            }
        }
    }
    new_mark(g, 0x160f, 0x1618, 0x1200, 0x1210, -2.0f, 248.0f);
    new_mark(g, 0x1610, 0x1620, 0x1204, 0x1214, -2.0f, 300.0f);
    new_mark(g, 0x1611, 0x1628, 0x1208, 0x1218, 425.0f, 180.0f);
    new_mark(g, 0x1612, 0x1630, 0x120c, 0x121c, 476.0f, 180.0f);
    frontend_header_0x4272e0<X>(g);
}

// ---- the screens between races (0x417960) ------------------------------------------

namespace fe {
// A player's loading percent (+0x20), below 0 (or a NaN: PUE1's test ah, 1; je) as 0.
inline float percent(u8* p) {
    const float v = at<float>(p, 0x20);
    return !(v >= 0.0f) ? 0.0f : v;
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
        const u32 c = p == ptr<u8>(g, 0x12d0) ? 0xff2e4851u : 0xff324538u;
        const float y = F(X(i) * X(row) + X(250.0f));  // 0x43c944
        dev(g)->Fill(CcColorInt{c}, 255.0f, y, F(X(percent(p)) * X(w) * X(0.01f)), 16.0f, GT_ALPHA_BLEND, false);  // 0x43c504
        GtFont* fo = font(g, 0x163c);
        fo->halign = GTFONTALIGN_START;
        fo->valign = GTFONTALIGN_CENTRE;
        const int32_t pc = ftol(X(percent(p)));
        if (at<u32>(g, 0x2a4) == 2)
            font(g, 0x163c)->Printf(258.0f, F(X(y) + X(8.0f)), xstr(0x441b00), player_name_0x42b4f0(p), pc);  // "%s (%d%%)"
        else
            font(g, 0x163c)->Printf(258.0f, F(X(y) + X(8.0f)), xstr(0x441af8), pc);  // "%d%%"
        if (!when_active || at<u8>(g, 0x23)) dev(g)->WriteScreen(ptr<GtImage>(g, 0x11b0), 0xff, ftol(X(y) + X(16.0f)));
        ++i;
    }
}
// "Press a key" (string 0x4c) at the bottom right, blinking.
template <class X>
void continue_prompt(Game* g) {
    char* s = lang(g, 0x4a);
    const float x = F(X(dev(g)->screen_w) - (X(gtfont_string_width(font(g, 0x1644), s)) + X(20.0f)));  // 0x43c6f8
    font(g, 0x1644)->SetColor(CcColorInt{first_half(g) ? 0xffffffffu : 0x7f7f7f7fu});
    font(g, 0x1644)->Print(x, 400.0f, s);
}
// A ranking's portrait, name and character name at row y.
template <class X>
void ranking_row(Game* g, u8* p, float y) {
    if (u8* c = ptr<u8>(p, 0x3c)) dev(g)->Blit(tex(c, 0x14), 20.0f, F(X(y) - X(16.0f)), false);
    GtFont* fo = font(g, 0x1644);
    fo->halign = GTFONTALIGN_START;
    fo->valign = GTFONTALIGN_CENTRE;
    font(g, 0x1644)->Printf(90.0f, y, player_name_0x42b4f0(p));  // (the name as the format)
    fo->halign = GTFONTALIGN_START;
    fo->valign = GTFONTALIGN_CENTRE;
    font(g, 0x1644)->Printf(320.0f, y, player_vehicle_name_0x42b520(p));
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
    mat.texture = tex(g, 0x11d0);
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
    const float norm = F(Fp::sqrt(X(50.0)));  // 0x43c930 (a double)
    clip.next = dev(g);
    // A corner: (sin, cos) of the times plus sqrt(k) times 25 (0x43c558), and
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
        const X q = m.dx > 0.0f ? X(0.5f) : X(-0.25f);  // 0x43c50c, 0x43c924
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
            const X x0 = X(i - 2) * X(sw) * X(0.1f);  // 0x43c5b0
            const X x1 = X(sw) * X(0.1f) + x0;
            const X y0 = X(rowm1) * X(sh) * X(0.1f);
            const float y1 = F(X(sh) * X(0.1f) + y0);
            const X t5 = X(at<float>(g, 0x10f0)) * X(5.0f);  // 0x43c568
            const float t5f = F(t5);
            const X t4 = X(at<float>(g, 0x10f0)) * X(4.0f);  // 0x43c508
            const float t4f = F(t4);
            put(va, move(X(col) + X(row), t5, t4), x0, y0, sw, sh);
            put(vb, move(X(row) + X(i), X(t5f), X(t4f)), x1, y0, sw, sh);
            put(vc, move(X(rowp1) + X(i), X(t5f), X(t4f)), x1, X(y1), sw, sh);
            put(vd, move(X(rowp1) + X(col), X(t5f), X(t4f)), x0, X(y1), sw, sh);
            clip.CcClippingRect::ProcessPoly(va, vb, vc, 0);
            clip.CcClippingRect::ProcessPoly(va, vc, vd, 0);
            ++i;
            col = fi(i - 1);
        } while (col <= 10.0f);  // 0x43c544 (test ah, 0x41; jnp: below or equal)
        ++j;
        row = fi(j - 1);
    } while (row <= 10.0f);
    dev(g)->End();
}
}  // namespace fe

// 0x4273c0 (PUE1 only): the whole screen filled with (0x7b, 0x40, 0x0e) (the
// fourth byte is the original's uninitialised stack; Fill's blend is off), then
// the image +0x11b4 centred across, its bottom at mid-height.
template <class X>
void frontend_backdrop_0x4273c0(Game* g) {
    GtDevice* d = dev(g);
    d->Fill(CcColorInt{0x000e407bu}, 0.0f, 0.0f, d->screen_w, d->screen_h, false);
    if (GtImage* im = ptr<GtImage>(g, 0x11b4)) {
        const float hw = F(X(dev(g)->screen_w) * X(0.5f));
        const int32_t x = ftol(X(hw) - X(im->GetWidth(0)) * X(0.5f));
        const float hh = F(X(dev(g)->screen_h) * X(0.5f));
        const int32_t y = ftol(X(hh) - X(im->GetHeight(0)));
        dev(g)->WriteScreen(im, x, y);
    }
}

template <class X>
void frontend_render_state2_0x417960(Game* g) {
    using Fp = pux::cc::Fpu<X>;
    GtDevice* d;
    switch (at<u32>(g, frame::kSub2)) {
    case 1:  // loading
    case 3: {
        const bool c1 = at<u32>(g, frame::kSub2) == 1;
        const float w = F(X(dev(g)->screen_w) - X(255.0f));  // 0x43c554
        const float row = F(X(ptr<GtImage>(g, 0x11b0)->GetHeight(0)) + X(16.0f));  // 0x43c538
        if (c1 && at<u32>(g, game::kMode) == 4) {
            // the attract demo's town: one bar, the first player's
            dev(g)->Fill(CcColorInt{0}, 255.0f, 250.0f, w, row, GT_ALPHA_NONE, false);
            u8* p = ptr<u8>(g, frame::kDrivers);
            dev(g)->Fill(CcColorInt{0xff2e4851u}, 255.0f, 250.0f, F(X(percent(p)) * X(w) * X(0.01f)), 16.0f, GT_ALPHA_BLEND, false);
            GtFont* fo = font(g, 0x163c);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            const int32_t pc = ftol(X(percent(p)));
            font(g, 0x163c)->Printf(258.0f, 258.0f, xstr(0x441b00), player_name_0x42b4f0(p), pc);  // "%s (%d%%)"
            dev(g)->WriteScreen(ptr<GtImage>(g, 0x11b0), 0xff, 0x10a);
            return;
        }
        loading_bars<X>(g, w, row, c1);
        return;
    }
    case 2: {  // the town's picture and "press a key"
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11ac), 0, 0xd3);
        if (tex(ptr<u8>(g, game::kTown), 0x178)) dev(g)->Blit(tex(ptr<u8>(g, game::kTown), 0x178), 26.0f, 234.0f, false);
        GtFont* fo = font(g, 0x1644);
        fo->halign = GTFONTALIGN_START;
        fo->valign = GTFONTALIGN_CENTRE;
        font(g, 0x1644)->SetColor(CcColorInt{first_half(g) ? 0xffffffffu : 0x7fffffffu});
        font(g, 0x1644)->Print(26.0f, 225.0f, lang(g, 0x4a));
        return;
    }
    case 4: {  // connecting
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x119c), 0, 0);
        const float x = F(X(f(g, 0xec)) * X(0.5f) + X(f(g, 0xe4)));
        const float y = F(X(f(g, 0xf0)) * X(0.5f) + X(f(g, 0xe8)));
        GtFont* fo = font(g, 0x1638);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        const i64 left = i64(fe::u64(at<i64>(g, 0x10f8)) - fe::u64(at<i64>(g, 0x10e0)) + 500000u);
        const int32_t secs = ftol(X(left) * X(1e-5));  // fmul qword 0x43c528
        font(g, 0x1638)->Printf(x, y, xstr(0x441ae4), secs);  // "Connecting (%d)..."
        frontend_header_0x4272e0<X>(g);
        return;
    }
    case 5: {  // a Delivery Express's results
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a8), 0, 0);
        GtFont* fo = font(g, 0x1644);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        {
            char* s = lang(g, 0x4c);
            font(g, 0x1644)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
        }
        GtTexture* const star = tex(g, 0x11bc);
        int32_t i = 0;
        for (u8* p = game_rank_0x41bda0(g); p; p = ptr<u8>(p, 0xc), ++i) {
            const float y = F(X(i) * X(34.0f) + X(117.0f));  // 0x43c540, 0x43d964
            ranking_row<X>(g, p, y);
            int32_t n = at<int32_t>(p, 0x54);
            if (n && star) {
                const int32_t h = star->GetOriginalHeight(0);
                dev(g)->Blit(star, 500.0f, F(X(y) - X(h) * X(0.5f)), false);
            }
            const int32_t most = static_cast<int32_t>((at<i64>(g, 0x1148) - 100000) / 999);
            if (n > most) n = most;
            if (n < 0) n = 0;
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1644)->Printf(570.0f, y, xstr(0x440084), n);  // "%d"
        }
        if (at<i64>(g, 0x1148) > 600000) continue_prompt<X>(g);
        return;
    }
    case 6: {  // a race's results (by money in Delivery Express, else by +0x48)
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a0), 0, 0);
        GtFont* fo = font(g, 0x1644);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        {
            char* s = lang(g, 0x4d);
            font(g, 0x1644)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
        }
        u8* p = at<int32_t>(g, game::kMode) == 1 ? game_rank_0x41bda0(g) : game_rank_0x41be30(g);
        for (int32_t i = 0; p; p = ptr<u8>(p, 0xc), ++i) {
            const float y = F(X(i) * X(34.0f) + X(117.0f));
            ranking_row<X>(g, p, y);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            const int32_t mode = at<int32_t>(g, game::kMode);
            const int32_t v = at<int32_t>(p, 0x48);
            if (mode == 1)
                font(g, 0x1644)->Printf(520.0f, y, xstr(0x440084), ftol(X(at<float>(p, 0x4c))));  // money
            else if (mode == 3)
                font(g, 0x1644)->Printf(520.0f, y, xstr(0x440078), v / 6000000 % 24, v / 100000 % 60);  // "%02d:%02d"
            else if (mode == 2)
                font(g, 0x1644)->Printf(500.0f, y, xstr(0x4400f0), v / 6000000 % 24, v / 100000 % 60, v / 1000 % 100);
        }
        continue_prompt<X>(g);
        return;
    }
    case 7: {  // the records (a records table of PickupExpress.cfg)
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a0), 0, 0);
        float top = 100.0f;
        u8* rec;
        char buf[0x40];  // (the original's: the last 0x40 bytes of its locals)
        if (at<u32>(g, 0x2a4) == 0) {
            const u32 mode = at<u32>(g, game::kMode);
            if (mode == 0) {  // championship: the level's name (0x441578, 0x2c apart)
                auto level = [&]() { return exe::ptr<char>(0x441578 + 0x2c * at<u32>(g, 0x12c4)); };
                char* s;
                if (crt::stricmp(level(), exe::str(0x441adc)) == 0)  // "easy"
                    s = lang(g, 0x2d);
                else if (crt::stricmp(level(), exe::str(0x441ad4)) == 0)  // "medium"
                    s = lang(g, 0x2e);
                else if (crt::stricmp(level(), exe::str(0x441acc)) == 0)  // "hard"
                    s = lang(g, 0x2f);
                else
                    s = lang(g, 0x20);
                crt::strcpy(buf, s);
                rec = static_cast<u8*>(config_record_0x40efc0(ptr<void>(g, game::kSettings), level(), 0xffffffffu));
            } else if (mode == 1) {
                const int32_t lo = static_cast<int32_t>(exe::ref<u32>(0x43c860 + 8 * at<u32>(g, 0x12c8)));
                crt::sprintf(buf, exe::str(0x440088), ptr<char>(ptr<u8>(g, 0x12c0), 0x14c), lo / 6000000 % 24,
                             lo / 100000 % 60);  // "%s (%02d:%02d)"
                rec = static_cast<u8*>(config_record_0x40efc0(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, 0x12c0), 0x14c), u32(lo)));
            } else {
                char* town = ptr<char>(ptr<u8>(g, 0x12c0), 0x14c);
                char* laps = lang(g, 0x4f);
                crt::sprintf(buf, exe::str(0x441ac0), town, at<int32_t>(g, 0x12cc), laps);  // "%s (%d %s)"
                rec = static_cast<u8*>(config_record_0x40efc0(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, 0x12c0), 0x14c), at<u32>(g, 0x12cc)));
            }
            GtFont* fo = font(g, 0x1644);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            font(g, 0x1644)->Printf(F(X(dev(g)->mode_w) * X(0.5f)), 55.0f, buf);  // (the title as the format)
            top = 110.0f;
        } else {  // after a network race: the table it changed
            GtFont* fo = font(g, 0x1644);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            const bool on = at<i64>(g, 0x10e0) / 100 % 500 < 250;
            font(g, 0x1644)->SetColor(CcColorInt{on ? 0xffffffffu : 0x7f7f7f7fu});
            char* s = lang(g, 0x4b);
            font(g, 0x1644)->Print(F(X(dev(g)->screen_w) * X(0.5f)), 50.0f, s);
            const u32 mode = at<u32>(g, game::kMode);
            if (mode == 0)
                rec = static_cast<u8*>(config_record_0x40efc0(ptr<void>(g, game::kSettings), ptr<char>(g, 0x1220), 0xffffffffu));
            else if (mode == 1)
                rec = static_cast<u8*>(config_record_0x40efc0(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, game::kTown), 0x14c),
                                                   exe::ref<u32>(0x43c860 + 8 * at<u32>(g, 0x116c))));
            else
                rec = static_cast<u8*>(
                    config_record_0x40efc0(ptr<void>(g, game::kSettings), ptr<char>(ptr<u8>(g, game::kTown), 0x14c), at<u32>(g, 0x1178)));
        }
        // Six entries of 0x40: +0x00 (byte) new, +0x01 driver, +0x11
        // character, +0x21 car, +0x38 points, +0x3c time.
        u8* e = rec;
        for (int32_t i = 0; i < 6; ++i, e += 0x40) {
            const float y = F(X(i) * X(34.0f) + X(top) + X(17.0f));  // 0x43c938
            u8* c = ptr<u8>(g, 0x123c);  // the characters (next +0x00, name +0x0c)
            while (c && crt::stricmp(ptr<char>(c, 0xc), reinterpret_cast<char*>(e + 0x11)) != 0) c = ptr<u8>(c, 0x0);
            if (c) dev(g)->Blit(tex(c, 0x14), 20.0f, F(X(y) - X(16.0f)), false);
            u32 colour = 0xffffffffu;
            if (at<u32>(g, 0x2a4) && e[0]) {
                auto s = Fp::sin_t(X(at<float>(g, 0x10f0)));
                const u8 a = u8(ftol(Fp::trig_mul(X(255.0f), xabs(s))));  // 0x43c554
                colour = (colour & 0xffffffu) | (u32(a) << 24);
            }
            font(g, 0x1644)->SetColor(CcColorInt{colour});
            GtFont* fo = font(g, 0x1644);
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1644)->Printf(90.0f, y, reinterpret_cast<char*>(e + 0x1));
            fo->halign = GTFONTALIGN_START;
            fo->valign = GTFONTALIGN_CENTRE;
            font(g, 0x1644)->Printf(290.0f, y, reinterpret_cast<char*>(e + 0x21));
            const u32 mode = at<u32>(g, game::kMode);
            fo->valign = GTFONTALIGN_CENTRE;
            fo->halign = GTFONTALIGN_START;
            if (mode == 0 || mode == 1) {
                font(g, 0x1644)->Printf(490.0f, y, xstr(0x440084), at<int32_t>(e, 0x38));  // "%d"
            } else {
                const int32_t t = at<int32_t>(e, 0x3c);
                font(g, 0x1644)->Printf(480.0f, y, xstr(0x4400f0), t / 6000000 % 24, t / 100000 % 60, t / 1000 % 100);
            }
        }
        if (at<u32>(g, 0x2a4)) continue_prompt<X>(g);
        return;
    }
    case 8: {  // the championship won
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a0), 0, 0);
        if (GtTexture* t = tex(g, 0x11d8)) {
            auto s = Fp::sin_t(X(at<float>(g, 0x10f0)));
            const float k = F(Fp::trig_mul(X(4.0f), xabs(s)));  // 0x43c508
            const float w = F(X(t->GetOriginalWidth(0)) * X(k));
            const float h = F(X(t->GetOriginalHeight(0)) * X(k));
            d = dev(g);
            const float y = F(X(d->screen_h) * X(0.5f) - X(h) * X(0.5f));
            const float x = F(X(d->screen_w) * X(0.5f) - X(w) * X(0.5f));
            d->BlitStretch(t, x, y, w, h, false);
        }
        GtFont* fo = font(g, 0x1644);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_CENTRE;
        d = dev(g);
        char* s = lang(g, 0x22);
        font(g, 0x1644)->Printf(F(X(d->screen_w) * X(0.5f)), F(X(d->screen_h) * X(0.5f)), s);  // (as the format)
        continue_prompt<X>(g);
        return;
    }
    case 9: {  // the credits: the lines of 0x442654 (char*[256]) rising
        credits_grid<X>(g);
        int32_t i = 0;
        for (u8* e = exe::ptr<u8>(0x442654); at<u32>(e, 0); e += 4) {
            GtFont* fo = font(g, 0x1644);
            fo->halign = GTFONTALIGN_CENTRE;
            fo->valign = GTFONTALIGN_START;
            d = dev(g);
            char* line = ptr<char>(e, 0);
            const X t5 = X(at<float>(g, 0x10f0)) * X(5.0f);
            const float x =
                F(Fp::trig_mul(X(10.0f), Fp::sin_t(t5 + X(i) * X(0.3f))) + X(d->screen_w) * X(0.5f));  // 0x43c620, 0x43c544
            const X t3 = X(at<float>(g, 0x10f0)) * X(3.0f);  // 0x43c55c
            const X cy = Fp::trig_mul(X(10.0f), Fp::cos_t(t3 + X(i) * X(0.4f))) + X(d->screen_h);  // 0x43c920
            const float y = F((cy + X(i) * X(20.0f)) - X(at<float>(g, 0x64)));  // 0x43c6f8; +0x58 the scroll
            ++i;
            font(g, 0x1644)->Print(x, y, line);
        }
        if (!((X(i) * X(20.0f) + X(dev(g)->screen_h)) - X(at<float>(g, 0x64)) >= X(0.0f))) {  // PUE1: below or NaN
            // all gone above the top: back to the main menu
            obj_0x428e20(ptr<u8>(g, game::kMainMenu));
            at<u32>(g, frame::kSubRequest) = 1;
            at<u32>(g, frame::kRequest) = 1;
        }
        return;
    }
    // PUE1 has no help screen (PT-BR's 10): its 10-13 are PT-BR's 11-14/15.
    case 10:
    case 11:
    case 12: {
        dev(g)->WriteScreen(ptr<GtImage>(g, 0x11a0), 0, 0);
        d = dev(g);
        const X hh = X(d->screen_h) * X(0.5f);
        const float hw = F(X(d->screen_w) * X(0.5f));  // stored (fstp)
        menu_draw_0x428c60<X>(ptr<void>(g, game::kMenu), F(X(hw) - X(200.0f)), F(hh - X(100.0f)), F(X(hw) + X(200.0f)),
                              F(hh + X(100.0f)));  // 0x43c94c, 0x43c6f4
        return;
    }
    case 13: {  // (0x417983) the backdrop, UI text 0x77 and the menu under it, the full width
        frontend_backdrop_0x4273c0<X>(g);
        char* s = lang(g, 0x77);
        const X th = X(gtfont_string_height(font(g, 0x1644), s));
        d = dev(g);
        GtFont* fo = font(g, 0x1644);
        fo->halign = GTFONTALIGN_CENTRE;
        fo->valign = GTFONTALIGN_START;
        const float y0 = F((X(d->screen_h) * X(0.5f) + th) + X(10.0f));  // 0x43c544
        d = dev(g);
        font(g, 0x1644)->Print(F(X(d->screen_w) * X(0.5f)), F(X(d->screen_h) * X(0.5f) + X(5.0f)), s);  // 0x43c568
        d = dev(g);
        menu_draw_0x428c60<X>(ptr<void>(g, game::kMenu), 0.0f, y0, d->screen_w, F(X(d->screen_h) - X(y0)));
        return;
    }
    default: return;
    }
}

#define PUX_FRONTEND_INSTANCES(X)                              \
    template void frontend_header_0x4272e0<X>(Game*);           \
    template void frontend_players_0x427490<X>(Game*);          \
    template void frontend_time_limit_0x427800<X>(Game*);       \
    template void frontend_name_entry_0x427940<X>(Game*);       \
    template void frontend_character_panel_0x427a90<X>(Game*);  \
    template void frontend_backdrop_0x4273c0<X>(Game*);         \
    template void frontend_vehicle_panel_0x427bd0<X>(Game*);    \
    template void frontend_town_panel_0x4283e0<X>(Game*);       \
    template void frontend_times_0x428780<X>(Game*);            \
    template void frontend_render_state1_0x416cc0<X>(Game*);    \
    template void frontend_render_state2_0x417960<X>(Game*);
PUX_FRONTEND_INSTANCES(pux::cc::Real)

}  // namespace pux::pue1::game
