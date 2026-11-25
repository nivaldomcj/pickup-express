/*
 * timer1ms: hold the Windows system timer at 1 ms for as long as it runs.
 *
 * Choppy audio in VMware Windows XP guests is commonly caused by the default
 * ~15.6 ms timer tick. XP's timer resolution is global (the finest request
 * from any process wins), so a process that calls timeBeginPeriod(1) and
 * stays alive keeps the whole guest at 1 ms. Start it at logon (HKCU Run key).
 *
 * No C runtime (Homebrew mingw-w64 targets UCRT, which XP lacks); Win32 only.
 * Build: see tools/xp/README.md
 */
#include <windows.h>
#include <mmsystem.h>

void __stdcall entry(void)
{
    /* One instance only. */
    HANDLE mutex = CreateMutexA(NULL, TRUE, "timer1ms");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
        ExitProcess(0);

    if (timeBeginPeriod(1) != TIMERR_NOERROR)
        ExitProcess(1);
    Sleep(INFINITE);
    ExitProcess(0);
}
