/*
 * cdcurve: measure how the CD line's volume control changes the CD music's
 * loudness on this machine (milestone 6.8, docs/game/cd-music.md "The CD volume
 * curve"), by recording the sound card's own output while MCI plays the disc.
 *
 *   cdcurve list                      mixer 0: its lines, their controls, the
 *                                     recording selector's items and states
 *   cdcurve select <item>             choose the recording selector's item, by
 *                                     its name (one word) or its number (a
 *                                     "Stereo Mix"-like loopback source)
 *   cdcurve measure <folder> <v,...>  for each CD volume value v (0..65535):
 *                                     the CD line's volume set as the game sets
 *                                     it, track 2 played from 01:00 (MCI, TMSF),
 *                                     3 s recorded after 0.5 s into
 *                                     <folder>\curve_<v>.wav (16-bit stereo
 *                                     44,100 Hz); the volume restored after
 *
 * Win32 only, no SDK headers and no C runtime: built by build.sh (clang-cl,
 * lld-link, import libraries from the .def files), sent to the VM by
 * tools/docker/winbuild.sh <disc> cdcurve.
 */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define WINAPI __stdcall
#define IMPORT __declspec(dllimport)

IMPORT void *WINAPI GetStdHandle(u32);
IMPORT int WINAPI WriteFile(void *, const void *, u32, u32 *, void *);
IMPORT void *WINAPI CreateFileA(const char *, u32, u32, void *, u32, u32, void *);
IMPORT int WINAPI CloseHandle(void *);
IMPORT void WINAPI Sleep(u32);
IMPORT void WINAPI ExitProcess(u32);
IMPORT char *WINAPI GetCommandLineA(void);
IMPORT int __cdecl wsprintfA(char *, const char *, ...);
IMPORT u32 WINAPI mixerGetDevCapsA(u32, void *, u32);
IMPORT u32 WINAPI mixerGetLineInfoA(void *, void *, u32);
IMPORT u32 WINAPI mixerGetLineControlsA(void *, void *, u32);
IMPORT u32 WINAPI mixerGetControlDetailsA(void *, void *, u32);
IMPORT u32 WINAPI mixerSetControlDetails(void *, void *, u32);
IMPORT u32 WINAPI mciSendCommandA(u32, u32, u32, void *);
IMPORT u32 WINAPI waveInOpen(void **, u32, const void *, u32, u32, u32);
IMPORT u32 WINAPI waveInPrepareHeader(void *, void *, u32);
IMPORT u32 WINAPI waveInAddBuffer(void *, void *, u32);
IMPORT u32 WINAPI waveInStart(void *);
IMPORT u32 WINAPI waveInReset(void *);
IMPORT u32 WINAPI waveInUnprepareHeader(void *, void *, u32);
IMPORT u32 WINAPI waveInClose(void *);

void *memset(void *d, int c, unsigned n);
void *memset(void *d, int c, unsigned n) {
    u8 *p = (u8 *)d;
    while (n--) *p++ = (u8)c;
    return d;
}

static void out(const char *s) {
    u32 n, len = 0;
    while (s[len]) ++len;
    WriteFile(GetStdHandle((u32)-11), s, len, &n, 0);
}
static int same(const char *a, const char *b) {
    for (;; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x != y) return 0;
        if (!x) return 1;
    }
}

/* ---- the mixer (0) ---- */
typedef struct {  /* MIXERLINEA (0xa8) */
    u32 size, destination, source, line, flags, user, component, channels, connections, controls;
    char short_name[16], name[64];
    u32 target_type, target_device;
    u16 mid, pid;
    u32 version;
    char target_name[32];
} Line;
typedef struct {  /* MIXERCONTROLA (0x94) */
    u32 size, id, type, flags, items;
    char short_name[16], name[64];
    u32 minimum, maximum, bounds[4], steps, metrics[5];
} Control;
typedef struct {  /* MIXERLINECONTROLSA (0x18) */
    u32 size, line, id_or_type, count, control_size;
    Control *controls;
} LineControls;
typedef struct {  /* MIXERCONTROLDETAILS (0x18) */
    u32 size, control, channels, items, detail_size;
    void *details;
} Details;
typedef struct {  /* MIXERCONTROLDETAILS_LISTTEXTA (0x48) */
    u32 param1, param2;
    char name[64];
} ListText;

#define MUX 0x70010001u  /* MIXERCONTROL_CONTROLTYPE_MUX */
#define MIXER_LIST 0x71010001u  /* MIXERCONTROL_CONTROLTYPE_MIXER */
#define VOLUME 0x50030001u
#define CD_COMPONENT 0x1005u
#define WAVEIN_COMPONENT 7u  /* MIXERLINE_COMPONENTTYPE_DST_WAVEIN */

static Control g_controls[64];
static ListText g_texts[32];
static u32 g_states[32 * 2];

static u32 line_controls(Line *l) {
    LineControls c;
    c.size = sizeof c, c.line = l->line, c.id_or_type = 0, c.count = l->controls > 64 ? 64 : l->controls;
    c.control_size = sizeof(Control), c.controls = g_controls;
    if (!c.count || mixerGetLineControlsA(0, &c, 0 /* ALL */)) return 0;
    return c.count;
}
static void print_line(Line *l, const char *indent) {
    char s[256];
    wsprintfA(s, "%sline %x \"%s\" component %x, %u channels, %u controls\r\n", indent, l->line, l->name, l->component,
              l->channels, l->controls);
    out(s);
    u32 n = line_controls(l);
    for (u32 i = 0; i < n; ++i) {
        Control *c = &g_controls[i];
        wsprintfA(s, "%s  control %x \"%s\" type %x, %u..%u, %u items\r\n", indent, c->id, c->name, c->type, c->minimum, c->maximum,
                  c->items);
        out(s);
        if ((c->type == MUX || c->type == MIXER_LIST) && c->items && c->items <= 32) {
            Details d;
            d.size = sizeof d, d.control = c->id, d.channels = 1, d.items = c->items, d.detail_size = sizeof(ListText), d.details = g_texts;
            if (mixerGetControlDetailsA(0, &d, 1 /* LISTTEXT */)) continue;
            d.detail_size = 4, d.details = g_states;
            mixerGetControlDetailsA(0, &d, 0);
            for (u32 k = 0; k < c->items; ++k) {
                wsprintfA(s, "%s    item %u \"%s\" (line %x): %s\r\n", indent, k, g_texts[k].name, g_texts[k].param1,
                          g_states[k] ? "selected" : "-");
                out(s);
            }
        } else if (c->type == VOLUME) {
            Details d;
            u32 v[2] = {0, 0};
            d.size = sizeof d, d.control = c->id, d.channels = 1, d.items = 0, d.detail_size = 4, d.details = v;
            if (!mixerGetControlDetailsA(0, &d, 0)) {
                wsprintfA(s, "%s    value %u\r\n", indent, v[0]);
                out(s);
            }
        }
    }
}
static void list(void) {
    u8 caps[48];
    char s[128];
    if (mixerGetDevCapsA(0, caps, sizeof caps)) {
        out("no mixer 0\r\n");
        return;
    }
    const u32 destinations = *(u32 *)(caps + 44);
    wsprintfA(s, "mixer 0 \"%s\": %u destinations\r\n", (char *)(caps + 8), destinations);
    out(s);
    for (u32 dst = 0; dst < destinations; ++dst) {
        Line l;
        memset(&l, 0, sizeof l);
        l.size = sizeof l, l.destination = dst;
        if (mixerGetLineInfoA(0, &l, 0 /* DESTINATION */)) continue;
        print_line(&l, "");
        const u32 sources = l.connections;
        for (u32 src = 0; src < sources; ++src) {
            Line m;
            memset(&m, 0, sizeof m);
            m.size = sizeof m, m.destination = dst, m.source = src;
            if (!mixerGetLineInfoA(0, &m, 1 /* SOURCE */)) print_line(&m, "    ");
        }
    }
}
/* The recording destination's selector (MUX or MIXER): its item named `name` alone selected. */
static int select_source(const char *name) {
    Line l;
    memset(&l, 0, sizeof l);
    l.size = sizeof l, l.component = WAVEIN_COMPONENT;
    if (mixerGetLineInfoA(0, &l, 3)) return out("no recording destination\r\n"), 0;
    u32 n = line_controls(&l);
    for (u32 i = 0; i < n; ++i) {
        Control *c = &g_controls[i];
        if ((c->type != MUX && c->type != MIXER_LIST) || !c->items || c->items > 32) continue;
        Details d;
        d.size = sizeof d, d.control = c->id, d.channels = 1, d.items = c->items, d.detail_size = sizeof(ListText), d.details = g_texts;
        if (mixerGetControlDetailsA(0, &d, 1)) continue;
        int found = -1, index = -1;  /* the item by its name, or by its number */
        if (name[0] >= '0' && name[0] <= '9' && !name[1]) index = name[0] - '0';
        for (u32 k = 0; k < c->items; ++k) {
            g_states[k] = index >= 0 ? (int)k == index : same(g_texts[k].name, name);
            if (g_states[k]) found = (int)k;
        }
        if (found < 0) return out("no such item\r\n"), 0;
        d.detail_size = 4, d.details = g_states;
        if (mixerSetControlDetails(0, &d, 0)) return out("the selection failed\r\n"), 0;
        out("selected\r\n");
        return 1;
    }
    return out("no selector on the recording destination\r\n"), 0;
}
/* The CD line's volume control, as the game finds it (0x424fc0). */
static u32 cd_volume_control(void) {
    Line l;
    memset(&l, 0, sizeof l);
    l.size = sizeof l, l.component = CD_COMPONENT;
    if (mixerGetLineInfoA(0, &l, 3)) return 0;
    Control c;
    memset(&c, 0, sizeof c);
    c.size = sizeof c;
    LineControls lc;
    lc.size = sizeof lc, lc.line = l.line, lc.id_or_type = VOLUME, lc.count = 1, lc.control_size = sizeof c, lc.controls = &c;
    if (mixerGetLineControlsA(0, &lc, 2)) return 0;
    return c.id;
}
static u32 cd_volume(u32 control, u32 set, u32 value) {
    u32 v[2] = {value, value};
    Details d;
    d.size = sizeof d, d.control = control, d.channels = 1, d.items = 0, d.detail_size = 4, d.details = v;
    if (set) return mixerSetControlDetails(0, &d, 0);
    mixerGetControlDetailsA(0, &d, 0);
    return v[0];
}

/* ---- recording ---- */
#define RATE 44100
#define FRAMES (RATE * 3)
static short g_pcm[FRAMES * 2];
typedef struct {  /* WAVEHDR */
    void *data;
    u32 length, recorded, user, flags, loops;
    void *next;
    u32 reserved;
} WaveHeader;

static int write_wav(const char *path, u32 bytes) {
    void *f = CreateFileA(path, 0x40000000, 0, 0, 2, 0x80, 0);
    if (f == (void *)-1) return 0;
    u32 h[11] = {0x46464952u, 36 + bytes, 0x45564157u, 0x20746d66u, 16, 0x00020001u, RATE, RATE * 4, 0x00100004u, 0x61746164u, bytes};
    u32 n;
    WriteFile(f, h, sizeof h, &n, 0);
    WriteFile(f, g_pcm, bytes, &n, 0);
    CloseHandle(f);
    return 1;
}
/* MCI: track 2 from 01:00:00 (TMSF) to its end; 0 when it plays. */
static u32 g_cd;
static u32 play_cd(void) {
    u32 p[3] = {0, 2 | (1u << 8), 0};
    return mciSendCommandA(g_cd, 0x806, 0x4 /* MCI_FROM */, p);
}
static void measure(const char *folder, const char *values) {
    char s[300];
    u32 open[5] = {0, 0, (u32) "cdaudio", 0, 0};
    if (mciSendCommandA(0, 0x803, 0x2000, open)) return out("MCI_OPEN cdaudio failed\r\n");
    g_cd = open[1];
    u32 set[3] = {0, 10, 0};
    mciSendCommandA(g_cd, 0x80d, 0x400, set);
    const u32 control = cd_volume_control();
    if (!control) return out("no CD volume control\r\n");
    const u32 before = cd_volume(control, 0, 0);
    wsprintfA(s, "CD volume control %x, value %u\r\n", control, before);
    out(s);
    const char *p = values;
    while (*p) {
        u32 v = 0;
        while (*p >= '0' && *p <= '9') v = v * 10 + (u32)(*p++ - '0');
        if (*p == ',') ++p;
        cd_volume(control, 1, v);
        const u32 got = cd_volume(control, 0, 0);
        u32 r = play_cd();
        if (r) {
            wsprintfA(s, "MCI_PLAY failed: %u\r\n", r);
            out(s);
            break;
        }
        Sleep(500);
        const u32 fmt[5] = {0x00020001u, RATE, RATE * 4, 0x00100004u, 0};  /* WAVEFORMATEX: PCM stereo 44,100 16-bit */
        void *wave = 0;
        WaveHeader h;
        memset(&h, 0, sizeof h);
        h.data = g_pcm, h.length = sizeof g_pcm;
        if ((r = waveInOpen(&wave, (u32)-1, fmt, 0, 0, 0))) {
            wsprintfA(s, "waveInOpen failed: %u\r\n", r);
            out(s);
            break;
        }
        waveInPrepareHeader(wave, &h, sizeof h);
        waveInAddBuffer(wave, &h, sizeof h);
        waveInStart(wave);
        for (int i = 0; i < 400 && !(h.flags & 1); ++i) Sleep(10);  /* WHDR_DONE */
        waveInReset(wave);
        waveInUnprepareHeader(wave, &h, sizeof h);
        waveInClose(wave);
        u32 stop[1] = {0};
        mciSendCommandA(g_cd, 0x808, 0, stop);
        char path[260];
        wsprintfA(path, "%s\\curve_%05u.wav", folder, v);
        write_wav(path, h.recorded);
        int peak = 0;
        for (u32 i = 0; i < h.recorded / 2; ++i) {
            int x = g_pcm[i] < 0 ? -g_pcm[i] : g_pcm[i];
            if (x > peak) peak = x;
        }
        wsprintfA(s, "volume %u (read back %u): %u bytes recorded, peak %d -> %s\r\n", v, got, h.recorded, peak, path);
        out(s);
        Sleep(300);
    }
    cd_volume(control, 1, before);
    mciSendCommandA(g_cd, 0x804, 0, 0);
}

/* The n-th argument (0: the first after the program's name), copied into buf. */
static int arg(int n, char *buf) {
    const char *p = GetCommandLineA();
    if (*p == '"') { ++p; while (*p && *p != '"') ++p; if (*p) ++p; }
    else while (*p && *p != ' ') ++p;
    for (int i = 0;; ++i) {
        while (*p == ' ') ++p;
        if (!*p) return 0;
        int k = 0;
        while (*p && *p != ' ') buf[k++] = *p++;
        buf[k] = 0;
        if (i == n) return 1;
    }
}

void entry(void) {
    char a[260], b[260], c[260];
    if (!arg(0, a)) out("usage: cdcurve list | select <item> | measure <folder> <v,...>\r\n");
    else if (same(a, "list")) list();
    else if (same(a, "select") && arg(1, b)) select_source(b);
    else if (same(a, "measure") && arg(1, b) && arg(2, c)) measure(b, c);
    else out("usage: cdcurve list | select <item> | measure <folder> <v,...>\r\n");
    ExitProcess(0);
}
