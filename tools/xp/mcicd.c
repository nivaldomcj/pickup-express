/*
 * mcicd: inspect the CD through MCI, the same API PickUp Express uses for
 * its CD-audio music.
 *
 *   mcicd [X:]            list tracks (type and length); default: first CD drive
 *   mcicd [X:] play N S   play track N for S seconds, then stop
 *
 * No C runtime (Homebrew mingw-w64 targets UCRT, which XP lacks); Win32 only.
 * Build: see tools/xp/README.md
 */
#include <windows.h>
#include <mmsystem.h>

static void out(const char *s)
{
    DWORD n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, lstrlenA(s), &n, NULL);
}

/* Send an MCI command string; print it and its error text on failure. */
static int mci(const char *cmd, char *ret, UINT retlen)
{
    char err[256], line[512];
    MCIERROR e = mciSendStringA(cmd, ret, retlen, NULL);
    if (e) {
        mciGetErrorStringA(e, err, sizeof err);
        wsprintfA(line, "mci \"%s\" failed: %s\r\n", cmd, err);
        out(line);
        return 0;
    }
    return 1;
}

/* Parse the n-th (0-based) space-separated argument after the program name. */
static int arg_int(const char *cmd, int n, int dflt)
{
    const char *p = cmd;
    int i = -1;
    if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p) p++; }
    else while (*p && *p != ' ') p++;
    for (;;) {
        while (*p == ' ') p++;
        if (!*p) return dflt;
        if (++i == n) break;
        while (*p && *p != ' ') p++;
    }
    if (*p < '0' || *p > '9') return dflt;
    int v = 0;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    return v;
}

static int has_play(const char *cmd)
{
    for (const char *p = cmd; p[0] && p[1] && p[2] && p[3] && p[4]; p++)
        if (p[0] == ' ' && (p[1] | 32) == 'p' && (p[2] | 32) == 'l' &&
            (p[3] | 32) == 'a' && (p[4] | 32) == 'y')
            return 1;
    return 0;
}

void __stdcall entry(void)
{
    char ret[128], cmd[128], line[256];
    const char *cl = GetCommandLineA();

    /* Optional drive argument "X:" anywhere on the command line. */
    char drive = 0;
    for (const char *p = cl; p[0] && p[1]; p++)
        if (p[1] == ':' && (p[2] == 0 || p[2] == ' ') && p > cl && p[-1] == ' ' &&
            ((p[0] | 32) >= 'a' && (p[0] | 32) <= 'z'))
            drive = p[0];
    if (drive)
        wsprintfA(cmd, "open %c: type cdaudio alias cd wait shareable", drive);
    else
        lstrcpyA(cmd, "open cdaudio alias cd wait shareable");
    if (!mci(cmd, ret, sizeof ret))
        ExitProcess(1);
    mci("set cd time format tmsf wait", ret, sizeof ret);

    if (has_play(cl)) {
        int skip = drive ? 1 : 0;   /* "X:" takes an argument slot */
        int track = arg_int(cl, 1 + skip, 2), secs = arg_int(cl, 2 + skip, 10);
        wsprintfA(cmd, "play cd from %d to %d", track, track + 1);
        wsprintfA(line, "playing track %d for %d s\r\n", track, secs);
        out(line);
        if (!mci(cmd, ret, sizeof ret)) {
            /* Last track: no "to". */
            wsprintfA(cmd, "play cd from %d", track);
            mci(cmd, ret, sizeof ret);
        }
        Sleep(secs * 1000);
        mci("status cd position", ret, sizeof ret);
        wsprintfA(line, "position after %d s: %s (tt:mm:ss:ff)\r\n", secs, ret);
        out(line);
        mci("stop cd wait", ret, sizeof ret);
    } else {
        mci("status cd media present", ret, sizeof ret);
        wsprintfA(line, "media present: %s\r\n", ret);
        out(line);
        if (mci("status cd number of tracks", ret, sizeof ret)) {
            int n = 0;
            for (const char *p = ret; *p >= '0' && *p <= '9'; p++) n = n * 10 + (*p - '0');
            wsprintfA(line, "tracks: %d\r\n", n);
            out(line);
            for (int t = 1; t <= n; t++) {
                char type[32] = "", len[32] = "";
                wsprintfA(cmd, "status cd type track %d", t);
                mci(cmd, type, sizeof type);
                wsprintfA(cmd, "status cd length track %d", t);
                mci(cmd, len, sizeof len);
                wsprintfA(line, "  track %d: %s, length %s (mm:ss:ff)\r\n", t, type, len);
                out(line);
            }
        }
    }
    mci("close cd", ret, sizeof ret);
    ExitProcess(0);
}
