/*
 * printkey <seconds>: wait, then press and release Print Screen.
 * Used to trigger the game's own screenshot (ScreenShots\imageNNN.tga, through
 * the renderer's ReadScreen) in a fullscreen game we can't type into from the
 * Run box: start printkey first, then the game; it fires into the game.
 * The VNC "Print" key did not reach the game.
 *
 * The key goes in through SendInput with the real scan code (E0 37), so
 * DirectInput sees DIK_SYSRQ (0xb7) and the window gets VK_SNAPSHOT (0x2c):
 * Pickup.exe's input handler (0x41e680) takes either.
 * Must run in the interactive desktop session (Run box), not over SSH.
 *
 * No C runtime (Homebrew mingw-w64 targets UCRT, which XP lacks); Win32 only.
 * Build: tools/xp/build.sh
 */
#include <windows.h>

static void key(DWORD flags)
{
    static INPUT in;   /* static: zeroed without memset (no C runtime) */
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = VK_SNAPSHOT;
    in.ki.wScan = 0x37;
    in.ki.dwFlags = KEYEVENTF_EXTENDEDKEY | flags;
    SendInput(1, &in, sizeof(in));
}

void __stdcall entry(void)
{
    const char *p = GetCommandLineA();
    if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p) p++; }
    else while (*p && *p != ' ') p++;
    while (*p == ' ') p++;
    int seconds = 0;
    while (*p >= '0' && *p <= '9') seconds = seconds * 10 + (*p++ - '0');
    if (seconds <= 0) {
        MessageBoxA(NULL, "usage: printkey <seconds>", "printkey", MB_OK);
        ExitProcess(2);
    }
    Sleep((DWORD)seconds * 1000);
    key(0);
    Sleep(100);   /* the game polls input once per frame */
    key(KEYEVENTF_KEYUP);
    ExitProcess(0);
}
