/*
 * clipsave <file>: write the clipboard's text (CF_UNICODETEXT) to <file> as UTF-8.
 * Used to get API Monitor's copied rows (Select All + Copy) out of the VM.
 * Must run in the interactive desktop session (Run box), not over SSH.
 *
 * No C runtime (Homebrew mingw-w64 targets UCRT, which XP lacks); Win32 only.
 * Build: tools/xp/build.sh
 */
#include <windows.h>

static void msg(const char *s)
{
    MessageBoxA(NULL, s, "clipsave", MB_OK);
}

void __stdcall entry(void)
{
    /* Output path = command line after the program name. */
    const char *p = GetCommandLineA();
    if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p) p++; }
    else while (*p && *p != ' ') p++;
    while (*p == ' ') p++;
    if (!*p) { msg("usage: clipsave <file>"); ExitProcess(2); }

    if (!OpenClipboard(NULL)) { msg("OpenClipboard failed"); ExitProcess(1); }
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (!h) { CloseClipboard(); msg("no text on the clipboard"); ExitProcess(1); }
    const WCHAR *w = (const WCHAR *)GlobalLock(h);
    int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, need);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, need, NULL, NULL);
    GlobalUnlock(h);
    CloseClipboard();

    HANDLE f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { msg("cannot create the output file"); ExitProcess(1); }
    DWORD n;
    WriteFile(f, buf, need - 1, &n, NULL);   /* without the trailing NUL */
    CloseHandle(f);
    ExitProcess(0);
}
