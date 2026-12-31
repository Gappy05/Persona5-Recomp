/* P5_AUTOBOOT (default on, 0 = off): from launch straight to the title screen.
 * Answers "No" to Thieves Guild, then skips the logos, the 20th anniversary
 * card and the opening movie with START until the 3D title scene runs (it is
 * the first one with hundreds of SPU jobs a frame), presses START once there to
 * open the main menu, and then never presses again. P5_AUTOBOOT_AT=<s>: seconds before the first press. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
extern volatile unsigned g_rsx_frame_draws;
extern uint32_t g_rsx_engine_frame;
extern unsigned long long g_jq_jobs;
extern volatile int g_p5_title, g_jq_dump_now;
#include "rsx_warmup.h"
static double now_s(void) { struct timespec t; timespec_get(&t, TIME_UTC); return (double)t.tv_sec + t.tv_nsec * 1e-9; }
/* The buttons to hold now: (DIGITAL2 << 8) | DIGITAL1. */
unsigned p5_autoboot_buttons(void)
{
    static int on = -1; static double t0, at; static uint32_t f0; static unsigned long long j0; static int busy; static unsigned last_draws; static double title;
    if (on == 0) return 0;
    if (on < 0) { const char* e = getenv("P5_AUTOBOOT"); on = !(e && *e == '0'); if (!on) return 0;
        e = getenv("P5_AUTOBOOT_AT"); at = e ? atof(e) : 1e9; t0 = now_s(); }
    const double t = now_s() - t0;
    if (title > 0) {                             /* on the title: one START, then hands off */
        const double q = t - title;
        if (q > 2.5) { on = 0; fprintf(stderr, "[autoboot] done\n"); }
        return q >= 2.0 && q < 2.2 ? 0x0008 : 0;
    }
    const uint32_t f = g_rsx_engine_frame;
    if (f != f0) {
        const double jobs = (double)(g_jq_jobs - j0) / (f - f0);
        const unsigned d = g_rsx_frame_draws;
        if (d != last_draws && (d > last_draws + 1 || last_draws > d + 1)) { fprintf(stderr, "[autoboot] t=%.2f frame %u: %u draws, %.0f jobs\n", t, f, d, jobs); last_draws = d; }
        { rsx_warmup_state ws; const int warming = rsx_warmup_progress(&ws) && ws.running;
          if (at > 1e8 && d >= 16 && t > 1.0 && !warming) at = t + 0.8; }   /* the first screen with the question on it */
        busy = jobs > 100.0 ? busy + 1 : 0;
        f0 = f; j0 = g_jq_jobs;
        if (busy >= 5) { title = t; g_p5_title = 1; g_jq_dump_now = 1; fprintf(stderr, "[autoboot] title scene reached at t=%.1f s\n", t); return 0; }
    }
    if (t > 180.0) { on = 0; return 0; }
    const double p = t - at;
    if (p < 0) return 0;
    if (p < 0.15) return 0x0040;                 /* DOWN: "No" */
    if (p >= 0.6 && p < 0.8) return 0x4000;      /* CROSS */
    if (p >= 2.6 && p < 2.8) return 0x4000;      /* CROSS: "Next" */
    if (p >= 4.0) { const double q = p - 4.0 - 0.6 * (int)((p - 4.0) / 0.6); if (q < 0.15) return 0x0008; }   /* START */
    return 0;
}
