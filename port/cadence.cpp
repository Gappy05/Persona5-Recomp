/* Frame rate and game speed.
 *
 * The engine draws at a target rate it keeps in memory (30 on the console) and advances the game by one step
 * per frame, so its speed is its frame rate: at 90 fps the game ran three times too fast. The console holds
 * the rate with a GPU label its vblank handler (0x8F62D4) opens every second vblank. Honouring that wait
 * (GCM_SEMA_ACQUIRE) gives 30 fps at the title, but 20 in the casino, which does 85 without it: a frame that
 * misses its vblank by little waits for the next. So the rate is held here, by the clock.
 *
 *   P5_FPS=30   the console's rate and speed (default)
 *   P5_FPS=60   twice the rate at the same speed: every step of time the RPCS3 "60 FPS" patch (TGEnigma, rexis)
 *               lists is halved, in memory for the constants (fps60_data.h) and in the lifted code for the
 *               instructions (fps60.json, switched by g_p5_60). Both come from outils/patch_60fps.py
 *   P5_FPS=0    no limit: the game speeds up with the frame rate, to measure performance only */
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "port_extension.h"
#include "ppu_memory.h"
#include "fps60_data.h"

extern "C" int g_p5_60;
int g_p5_60 = 0;   /* the guard of every instruction in fps60.json */

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

static const uint32_t kTargetRate = 0x01182C30u + 0x2Cu;   /* the engine's settings, field "target rate" */
static int s_fps = 30;

static void prepare(const char*)
{
    const char* e = getenv("P5_FPS");
    if (e && *e) s_fps = atoi(e);
    if (s_fps != 0 && s_fps != 30 && s_fps != 60) {
        fprintf(stderr, "[cadence] P5_FPS=%s ignored (30, 60 or 0)\n", e);
        s_fps = 30;
    }
    fprintf(stderr, "[cadence] P5_FPS=%d\n", s_fps);
    if (!getenv("PS3RECOMP_FRAME_QPC")) _putenv_s("PS3RECOMP_FRAME_QPC", "1");   /* GetTickCount moves by 15.6 ms */
}

/* The guest image is loaded, nothing has run yet. */
static void start(const char*)
{
    if (s_fps != 60) return;
    unsigned done = 0;
    for (const auto& c : kStep60)
        if (vm_read32(c.addr) == c.at30) { vm_write32(c.addr, c.at60); ++done; }
    g_p5_60 = 1;
    fprintf(stderr, "[cadence] 60: %u of %u steps of time halved\n", done, (unsigned)(sizeof kStep60 / sizeof *kStep60));
}

static void frame_poll(void)
{
    /* The engine writes 30 when it starts. */
    if (s_fps == 60 && vm_base && vm_read32(kTargetRate) == 30) vm_write32(kTargetRate, 60);
}

/* Called once per frame shown, on the thread that walks the command buffer: returns when the frame is due. */
void p5_cadence_wait(void)
{
    static LARGE_INTEGER hz;
    static LONGLONG due;
    static HANDLE timer;
    if (!s_fps) return;
    if (!hz.QuadPart) {
        QueryPerformanceFrequency(&hz);
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    const LONGLONG period = hz.QuadPart / s_fps;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    due += period;
    /* A frame late by less than one period is made up for, the average stays exact; past that, start again. */
    if (now.QuadPart - due > period || due - now.QuadPart > period) { due = now.QuadPart; return; }
    for (;;) {
        QueryPerformanceCounter(&now);
        const LONGLONG left = due - now.QuadPart;
        if (left <= 0) return;
        const LONGLONG us = left * 1000000 / hz.QuadPart;
        if (us < 1000) { YieldProcessor(); continue; }   /* the timer is up to 1 ms late */
        LARGE_INTEGER t;
        t.QuadPart = -(us - 900) * 10;
        if (timer && SetWaitableTimer(timer, &t, 0, NULL, NULL, FALSE)) WaitForSingleObject(timer, 50);
        else Sleep(1);
    }
}

struct p5_cadence_init {
    p5_cadence_init()
    {
        PortExtensionCallbacks c = {};
        c.prepare = prepare;
        c.start = start;
        c.frame_poll = frame_poll;
        port_extension_register(&c);
    }
};
static p5_cadence_init s_init;
#endif
