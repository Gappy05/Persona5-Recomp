/* Windows 11 slows a process whose window is not in front (efficiency mode) and
 * lets its timers coalesce; a game's threads wait on each other all the time, so
 * it lost a third of its frame rate. Opt out, and run a step above the desktop's
 * programs. P5_PRIORITY=0: leave the process as Windows started it. */
#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
typedef struct { ULONG Version, ControlMask, StateMask; } p5_throttle;
__attribute__((constructor)) static void init(void)
{
    const char* e = getenv("P5_PRIORITY");
    if (e && *e == '0') return;
    typedef BOOL (WINAPI *set_fn)(HANDLE, int, LPVOID, DWORD);
    set_fn f = (set_fn)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation");
    p5_throttle t = { 1, 1 | 4, 0 };      /* EXECUTION_SPEED and IGNORE_TIMER_RESOLUTION, both off */
    const int ok = f && f(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &t, sizeof t);
    const int pr = SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    fprintf(stderr, "[p5] power throttling %s, priority %s\n", ok ? "off" : "unchanged", pr ? "above normal" : "unchanged");
}
/* The job units are compiled for round toward zero (SPU_NATIVE_RZ, CMakeLists.txt). */
__attribute__((constructor)) static void float_mode(void) { _putenv_s("SPU_FLOAT_RZ", "1"); }
#endif
