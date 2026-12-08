// Cc.dll's GtFont (gttexture.h), following the original's code (addresses
// below; docs/port/cc-replacement.md, "Step 4.6.3"; docs/engine/engine-cc.md, "Textures and
// fonts").
#include "ccmath_impl.h"
#include "gttexture.h"
#include "mesh.h"  // CcMaterial
#include "probe.h"
#include "ccsyms.h"
#include "gtvcall.h"

extern "C" {
FILE* __cdecl fopen(const char* path, const char* mode);
int __cdecl fclose(FILE* f);
unsigned __cdecl fread(void* dst, unsigned size, unsigned n, FILE* f);
int __cdecl fseek(FILE* f, long off, int origin);
long __cdecl ftell(FILE* f);
int __cdecl atoi(const char* s);
int __cdecl _stricmp(const char* a, const char* b);
int __cdecl vsprintf(char* buf, const char* fmt, __builtin_va_list ap);
double __cdecl floor(double v);
}

inline void* operator new(decltype(sizeof 0), void* p) noexcept { return p; }

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
namespace nf = pux::cc::nf;
using u8 = unsigned char;

struct Glyph {  // GtFontChar's fields
    int x, y, w, h;
    Ptr32<GtTextureReference> ref;
};
inline Glyph* glyph(GtFont* f, unsigned c) { return ptr_as<Glyph>(f->chars[c]); }
inline void* slot(GtDevice* d, unsigned off) { return (*reinterpret_cast<void***>(d))[off / 4]; }  // MSVC target; else gtvcall.h
// A 32-bit move, as the original's (an x87 load and store would quieten a signalling NaN).
inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
// A float's bits, read from memory (the original passes its arguments on with
// integer moves, so a signalling NaN stays one).
inline unsigned bits(const float& f) { return *reinterpret_cast<const volatile unsigned*>(&f); }
inline unsigned length(const char* s) {
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}
inline float floor_f(float v) { return F(X(floor(v))); }
// GtFont::ReadLine, also inlined twice in Read: the line up to 0, '\n' or
// '\r' into line, one '\n' or '\r' after it skipped. 0 at the end of the
// data, and then line is not terminated when the data ended inside it.
char* read_line(char* p, char* end, char* q) {
    if (p != end) {
        for (;;) {
            const char c = *p;
            if (!c || c == '\n' || c == '\r') break;
            *q++ = c;
            if (++p == end) break;
        }
    }
    if (!(p < end)) return nullptr;
    if (p[1] == '\n' || p[1] == '\r') ++p;
    *q = 0;
    return p == end ? nullptr : p + 1;
}
}  // namespace

// The measures, cdecl with a format; each returns its ST(0) unrounded. Over
// the formatted text (256 bytes on the stack): a glyph advances by its width
// plus the font's hspace, a code above 7 without a glyph by hspace + 4.

// Print and PutChar called with their floats as bits (see bits()).

// 0x1003fc30: the widest line, times the scale.
// The measures are exports defined here (gttexture.h: they return ST(0) unrounded).
extern "C" pux::cc::Real __cdecl gtfont_string_width(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringWidth@GtFont@@QAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_line_width(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetLineWidth@GtFont@@IAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_string_height(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetStringHeight@GtFont@@QAAMPADZZ");
extern "C" pux::cc::Real __cdecl gtfont_line_height(GtFont* f, char* fmt, ...) CC_MSVC_NAME("?GetLineHeight@GtFont@@IAAMPADZZ");

extern "C" pux::cc::Real __cdecl gtfont_string_width(GtFont* f, char* fmt, ...) {
    if (!fmt) return 0;
    u8 buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(reinterpret_cast<char*>(buf), fmt, ap);
    __builtin_va_end(ap);
    X cur = 0;
    float widest = 0;
    for (const u8* p = buf;; ++p) {
        const unsigned c = *p;
        if (!c || c == 10) {
            if (nf::lt(X(widest), cur)) widest = F(cur);  // PUE1 0x100403e0: a NaN too
            cur = 0;
        }
        if (!c) break;
        if (Glyph* g = glyph(f, c)) {
            cur += X(g->w);
            cur += X(f->hspace);
        } else if (c > 7) {
            cur += X(f->hspace + 4);
        }
    }
    return X(widest) * f->scale;
}
// 0x1003fcf0: the first line's width, times the scale.
extern "C" pux::cc::Real __cdecl gtfont_line_width(GtFont* f, char* fmt, ...) {
    if (!fmt) return 0;
    u8 buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(reinterpret_cast<char*>(buf), fmt, ap);
    __builtin_va_end(ap);
    X cur = 0;
    for (const u8* p = buf;; ++p) {
        const unsigned c = *p;
        if (!c || c == 10) break;
        if (Glyph* g = glyph(f, c)) {
            cur += X(g->w);
            cur += X(f->hspace);
        } else if (c > 7) {
            cur += X(f->hspace + 4);
        }
    }
    return cur * f->scale;
}
// 0x1003fd80: the sum of the lines' tallest glyphs, plus 1, times the scale.
extern "C" pux::cc::Real __cdecl gtfont_string_height(GtFont* f, char* fmt, ...) {
    if (!fmt) return 0;
    u8 buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(reinterpret_cast<char*>(buf), fmt, ap);
    __builtin_va_end(ap);
    X total = 0, tallest = 0;
    for (const u8* p = buf;; ++p) {
        const unsigned c = *p;
        if (!c || c == 10) {
            total = total + tallest;
            tallest = 0;
        }
        if (!c) break;
        if (Glyph* g = glyph(f, c)) {
            const X h = X(g->h);
            const float hf = F(h);
            if (!(h <= tallest)) tallest = X(hf);
        }
    }
    return (total + X(1.0f)) * f->scale;
}
// 0x1003fe20: the first line's tallest glyph, plus 1, times the scale.
extern "C" pux::cc::Real __cdecl gtfont_line_height(GtFont* f, char* fmt, ...) {
    if (!fmt) return 0;
    u8 buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(reinterpret_cast<char*>(buf), fmt, ap);
    __builtin_va_end(ap);
    X tallest = 0;
    for (const u8* p = buf;; ++p) {
        const unsigned c = *p;
        if (!c || c == 10) break;
        if (Glyph* g = glyph(f, c)) {
            const X h = X(g->h);
            const float hf = F(h);
            if (!(h <= tallest)) tallest = X(hf);
        }
    }
    return (tallest + X(1.0f)) * f->scale;
}

int GtFont::GetStringRows(char* fmt, ...) {  // 0x1003feb0: the lines (0 or 10 each)
    if (!fmt) return 0;
    char buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    __builtin_va_end(ap);
    int rows = 0;
    for (const char* p = buf;; ++p) {
        const char c = *p;
        if (!c || c == '\n') ++rows;
        if (!c) return rows;
    }
}

// ---- settings -----------------------------------------------------------------------

void GtFont::Align(GTFONTALIGN h, GTFONTALIGN v) { halign = h, valign = v; }  // 0x10006710
void GtFont::Scale(float s) { put_u(&scale, &s); }                            // 0x10006780: bits, not through x87
void GtFont::EnableSubpixel() { subpixel = true; }                            // 0x10006790
void GtFont::SetColor(CcColorInt c) { colour = c; }                           // 0x1003f8e0
GtFont& GtFont::operator=(const GtFont& b) {                                  // 0x100067b0
    for (int i = 0; i < 0x108; ++i) reinterpret_cast<volatile unsigned*>(this)[i] = reinterpret_cast<const unsigned*>(&b)[i];
    return *this;
}

// ---- life ---------------------------------------------------------------------------

GtFont::GtFont(GtDevice* d, char* path) {  // 0x1003f7b0
    device = d;
    subpixel = false;
    scale = 1.0f;
    halign = valign = GTFONTALIGN_START;
    colour.value = 0xffffffffu;
    void* m = ::operator new(0x18);
    group = m ? new (m) GtTextureGroup(device) : nullptr;
    if (path) group->AddSearchPath(path);
    hspace = 0;
    for (Ptr32<GtFontChar>& c : chars) c = nullptr;
}
GtFont::~GtFont() {  // 0x1003f820: the glyphs (not their references), then the group
    for (GtFontChar* c : chars) ::operator delete(c);
    if (GtTextureGroup* g = group) {
        g->~GtTextureGroup();
        ::operator delete(g);
    }
}
int GtFont::Load(char* file) {  // 0x1003f860
    for (Ptr32<GtFontChar>& c : chars) {
        ::operator delete(c);
        c = nullptr;
    }
    group->Flush();
    return Read(file);
}
void GtFont::Unload() {  // 0x1003f8b0
    for (Ptr32<GtFontChar>& c : chars) {
        ::operator delete(c);
        c = nullptr;
    }
    group->Flush();
}
char* GtFont::ReadLine(char* p, char* end, char* line) { return read_line(p, end, line); }  // 0x10040150

// 0x100401b0: the whole file read, then from the line "[Font]" on, lines
// "key = tokens" (or "key tokens"; quotes keep a space or '=' in the key):
//   HSpace = n            the spacing
//   'c' = x y w h name    glyph c (unless already loaded) from the group's
//                         texture name (passed as a format)
// up to a line whose key is "[...]". True once the file is read. Tokens
// past the 16th overwrite the line's first bytes, as in the original's frame.
bool GtFont::Read(char* file) {
    CC_PROBE(GtFontRead);
    FILE* f = fopen(file, "rb");
    if (!f) return false;
    fseek(f, 0, 2);
    const unsigned size = (unsigned)ftell(f);
    fseek(f, 0, 0);
    char* const buf = static_cast<char*>(::operator new(size));
    if (!buf) {
        fclose(f);
        return false;
    }
    if (fread(buf, 1, size, f) != size) {
        fclose(f);
        ::operator delete(buf);
        return false;
    }
    fclose(f);
    char* const end = buf + size;
    union {
        struct {
            char* tok[16];
            char line[256];
        } s;
        char* all[80];
    } u;
    char* const line = u.s.line;
    char* p = buf;
    for (;;) {
        p = read_line(p, end, line);
        if (!_stricmp(line, "[Font]")) {
            if (!p) goto done;
            break;
        }
        if (!p) goto done;
    }
    do {
        p = read_line(p, end, line);
        if (length(line) <= 3) continue;
        {
            bool quoted = false;
            char* q = line;
            for (;;) {
                if (!quoted && (*q == '=' || *q == ' ')) break;
                if (*q == '\'') quoted = !quoted;
                if (!*++q) goto next;
            }
            const char sep = *q;
            *q++ = 0;
            if (sep == ' ') {
                while (*q == ' ') ++q;
                if (*q++ != '=') goto next;
            }
            while (*q == ' ') ++q;
            int n = 0;
            while (*q) {
                u.all[n++] = q;
                while (*q != ' ')
                    if (!*++q) goto tokens;
                *q++ = 0;
                while (*q == ' ') ++q;
            }
        tokens:
            if (line[0] == '[' && line[length(line) - 1] == ']') goto done;
            if (!_stricmp(line, "HSpace") && n == 1) {
                hspace = atoi(u.all[0]);
            } else if (length(line) == 3 && line[0] == '\'' && line[2] == '\'' && n == 5) {
                const unsigned c = static_cast<u8>(line[1]);
                if (!chars[c]) {
                    Glyph* g = static_cast<Glyph*>(::operator new(0x14));
                    if (g) g->h = g->w = g->y = g->x = 0, g->ref = nullptr;
                    g->ref = group->LoadTexture(u.all[4]);
                    if (!g->ref) {
                        ::operator delete(g);
                    } else {
                        g->x = atoi(u.all[0]);
                        g->y = atoi(u.all[1]);
                        g->w = atoi(u.all[2]);
                        g->h = atoi(u.all[3]);
                        chars[c] = reinterpret_cast<GtFontChar*>(g);
                    }
                }
            }
        }
    next:;
    } while (p);
done:
    ::operator delete(buf);
    return true;
}

// ---- drawing ------------------------------------------------------------------------

// 0x1003ff00: glyph c at x, y through the device (no glyph: a 4 x 4 square
// scaled, +0xa0); the advance added to x. A material is made and destroyed
// on the way, unused.
float GtFont::PutChar(float x, float y, int c) {
    CC_PROBE(GtFontPutChar);
    CcMaterial unused;
    float r;
    if (Glyph* g = glyph(this, unsigned(c))) {
        GtTexture* t = g->ref->GetTexture();
        const float u0 = F(X(g->x)), v0 = F(X(g->y));
        const float u1 = F(X(g->w + g->x)), v1 = F(X(g->h + g->y));
        if (*reinterpret_cast<const unsigned*>(&scale) == 0x3f800000u) {
            if (colour.value == 0xffffffffu) {
#if CC_MSVC_ABI
                using Blit = void(__thiscall*)(GtDevice*, GtTexture*, unsigned, unsigned, float, float, float, float, int);
                reinterpret_cast<Blit>(slot(device, 0x60))(device, t, bits(x), bits(y), u0, v0, u1, v1, 0);
#else
                pux::cc::gtv::vcall<0x60>(device, t, bits(x), bits(y), u0, v0, u1, v1, 0);
#endif
            } else {
#if CC_MSVC_ABI
                using Blit = void(__thiscall*)(GtDevice*, GtTexture*, unsigned, unsigned, float, float, float, float, unsigned, int);
                reinterpret_cast<Blit>(slot(device, 0x5c))(device, t, bits(x), bits(y), u0, v0, u1, v1, colour.value, 0);
#else
                pux::cc::gtv::vcall<0x5c>(device, t, bits(x), bits(y), u0, v0, u1, v1, colour.value, 0);
#endif
            }
            r = F((X(g->w) + X(hspace)) + X(x));
        } else {
            const float h = F((X(v1) - X(v0)) * scale);
            const float w = F((X(u1) - X(u0)) * scale);
            if (colour.value == 0xffffffffu) {
#if CC_MSVC_ABI
                using Blit = void(__thiscall*)(GtDevice*, GtTexture*, unsigned, unsigned, float, float, float, float, float, float, int);
                reinterpret_cast<Blit>(slot(device, 0x80))(device, t, bits(x), bits(y), w, h, u0, v0, u1, v1, 0);
#else
                pux::cc::gtv::vcall<0x80>(device, t, bits(x), bits(y), w, h, u0, v0, u1, v1, 0);
#endif
            } else {
#if CC_MSVC_ABI
                using Blit = void(__thiscall*)(GtDevice*, GtTexture*, unsigned, unsigned, float, float, float, float, float, float,
                                               unsigned, int);
                reinterpret_cast<Blit>(slot(device, 0x7c))(device, t, bits(x), bits(y), w, h, u0, v0, u1, v1, colour.value, 0);
#else
                pux::cc::gtv::vcall<0x7c>(device, t, bits(x), bits(y), w, h, u0, v0, u1, v1, colour.value, 0);
#endif
            }
            r = F(X(g->w + hspace) * scale + X(x));
        }
    } else {
        const float s = F(X(scale) * X(4.0f));
#if CC_MSVC_ABI
        using Box = void(__thiscall*)(GtDevice*, unsigned, unsigned, unsigned, float, float, int);
        reinterpret_cast<Box>(slot(device, 0xa0))(device, colour.value, bits(x), bits(y), s, s, 0);
#else
        pux::cc::gtv::vcall<0xa0>(device, colour.value, bits(x), bits(y), s, s, 0);
#endif
        r = F(X(hspace + 4) * scale + X(x));
    }
    return r;
}

// 0x1003f940. The lines are aligned with the line widths (from the
// character after each line break); the next line's height is measured from
// the character after the previous line's start (the original's slip), and
// every measure takes the text as its format.
void GtFont::Print(float x, float y, char* s) {
    CC_PROBE(GtFontPrint);
    float dx = 0;
    float lh = F(gtfont_line_height(this, s));
    if (halign == GTFONTALIGN_CENTRE) dx = F(gtfont_line_width(this, s) * X(-0.5f));
    else if (halign == GTFONTALIGN_END) dx = F(Fp::neg(gtfont_line_width(this, s)));
    if (valign == GTFONTALIGN_CENTRE) y = F(X(y) - gtfont_string_height(this, s) * X(0.5f));
    else if (valign == GTFONTALIGN_END) y = F(X(y) - gtfont_string_height(this, s));
    if (!subpixel) {
        x = floor_f(x);
        dx = floor_f(dx);
        y = floor_f(y);
    }
    char* mark = s;
    for (char* p = s; *p; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        switch (static_cast<signed char>(c)) {
        case 1: colour.value = 0xffff0000u; break;
        case 2: colour.value = 0xff00ff00u; break;
        case 3: colour.value = 0xff0000ffu; break;
        case 4: colour.value = 0xffffff00u; break;
        case 5: colour.value = 0xffff00ffu; break;
        case 6: colour.value = 0xff00ffffu; break;
        case 7: colour.value = 0xffffffffu; break;
        case 10:
            if (halign == GTFONTALIGN_START) dx = 0;
            else if (halign == GTFONTALIGN_CENTRE) dx = F(gtfont_line_width(this, p + 1) * X(-0.5f));
            else if (halign == GTFONTALIGN_END) dx = F(Fp::neg(gtfont_line_width(this, p + 1)));
            y = F(X(lh) + X(y));
            lh = F(gtfont_line_height(this, mark + 1));
            if (!subpixel) {
                dx = floor_f(dx);
                y = floor_f(y);
            }
            mark = p + 1;
            break;
        default: dx = F(X(gtfont_put_char(this, F(X(dx) + X(x)), bits(y), c)) - X(x)); break;
        }
    }
    scale = 1.0f;
    halign = GTFONTALIGN_START, valign = GTFONTALIGN_START;
    subpixel = false;
    colour.value = 0xffffffffu;
}
void GtFont::Printf(float x, float y, char* fmt, ...) {  // 0x1003f8f0
    char buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    __builtin_va_end(ap);
    gtfont_print(this, bits(x), bits(y), buf);
}
void GtFont::PrintDepth(float x, float y, float a, float b, char* s) {  // 0x1003fbf0
#if CC_MSVC_ABI
    using Depth = void(__thiscall*)(GtDevice*, unsigned, unsigned);
    using Undo = void(__thiscall*)(GtDevice*);
    reinterpret_cast<Depth>(slot(device, 0x54))(device, bits(a), bits(b));
#else
    pux::cc::gtv::vcall<0x54>(device, bits(a), bits(b));
#endif
    gtfont_print(this, bits(x), bits(y), s);
#if CC_MSVC_ABI
    reinterpret_cast<Undo>(slot(device, 0x58))(device);
#else
    pux::cc::gtv::vcall<0x58>(device);
#endif
}
void GtFont::PrintDepthf(float x, float y, float a, float b, char* fmt, ...) {  // 0x1003fb80
    char buf[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    __builtin_va_end(ap);
#if CC_MSVC_ABI
    using Depth = void(__thiscall*)(GtDevice*, unsigned, unsigned);
    using Undo = void(__thiscall*)(GtDevice*);
    reinterpret_cast<Depth>(slot(device, 0x54))(device, bits(a), bits(b));
#else
    pux::cc::gtv::vcall<0x54>(device, bits(a), bits(b));
#endif
    gtfont_print(this, bits(x), bits(y), buf);
#if CC_MSVC_ABI
    reinterpret_cast<Undo>(slot(device, 0x58))(device);
#else
    pux::cc::gtv::vcall<0x58>(device);
#endif
}
