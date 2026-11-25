/*
 * timerres: print the current Windows timer resolution in 100 ns units and ms.
 * Uses ntdll!NtQueryTimerResolution.
 *
 * No C runtime (Homebrew mingw-w64 targets UCRT, which XP lacks); Win32 only.
 * Build: see tools/xp/README.md
 */
#include <windows.h>
#include <mmsystem.h>

typedef LONG (NTAPI *QueryFn)(PULONG coarsest, PULONG finest, PULONG current);

static void out(const char *s)
{
    DWORD n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, lstrlenA(s), &n, NULL);
}

/* 100 ns units -> "15.625 ms" (3 decimals). */
static void fmt_ms(char *buf, ULONG units)
{
    wsprintfA(buf, "%lu.%03lu ms", units / 10000, (units % 10000) / 10);
}

void __stdcall entry(void)
{
    QueryFn query = (QueryFn)GetProcAddress(GetModuleHandleA("ntdll.dll"),
                                            "NtQueryTimerResolution");
    ULONG coarsest = 0, finest = 0, current = 0;
    char a[32], b[32], c[32], line[160];

    /* "timerres set": request 1 ms in this process first (diagnostics). */
    const char *cmd = GetCommandLineA();
    int set = 0;
    for (const char *p = cmd; p[0] && p[1] && p[2] && p[3]; p++)
        if (p[0] == ' ' && (p[1] | 32) == 's' && (p[2] | 32) == 'e' && (p[3] | 32) == 't')
            set = 1;
    if (set) {
        UINT rc = timeBeginPeriod(1);
        wsprintfA(line, "timeBeginPeriod(1) = %u\r\n", rc);
        out(line);
    }

    if (!query || query(&coarsest, &finest, &current) != 0) {
        out("NtQueryTimerResolution failed\r\n");
        ExitProcess(1);
    }
    fmt_ms(a, current);
    fmt_ms(b, finest);
    fmt_ms(c, coarsest);
    wsprintfA(line, "timer resolution: current %s (finest %s, coarsest %s)\r\n", a, b, c);
    out(line);
    ExitProcess(0);
}
