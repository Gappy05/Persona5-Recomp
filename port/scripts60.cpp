/* Called by the lifted code in place of the instructions fps60.json names, at 60 images per second only. */
#include "ppu_recomp.h"

/* The script interpreters count frames in whole numbers, so their step cannot be halved: each script and each
 * message timer counts one frame in two instead. The state is kept here, by guest object, and not by a global
 * parity: two objects never wait for each other and the count stays exact when frames are late. */
static bool every_other(uint32_t obj, uint32_t salt)
{
    static uint64_t slot[2][4096];
    uint64_t* s = &slot[salt][(obj >> 4) & 4095];
    const uint64_t v = __atomic_load_n(s, __ATOMIC_RELAXED);
    const bool count = (v >> 1) != obj || !(v & 1);
    __atomic_store_n(s, (uint64_t)obj << 1 | (count ? 1u : 0u), __ATOMIC_RELAXED);
    return count;
}

/* 0x1F2638: frames spent in the current opcode (r4) and in the script (r5). The first frame of an opcode
 * always counts, the interpreter tells a new opcode by its zero. */
void p5_script_tick(ppu_context* ctx)
{
    const bool tick = every_other((uint32_t)ctx->gpr[29], 0);
    if (!tick && (uint32_t)ctx->gpr[4]) return;
    ctx->gpr[4] += 1;
    ctx->gpr[5] += 1;
}

/* 0x575FC4 and after: frames left before a message closes, 1 or 4 (fast-forward) at a time. */
static void wait_step(ppu_context* ctx, int reg, int step)
{
    if (every_other((uint32_t)ctx->gpr[31], 1)) ctx->gpr[reg] -= step;
}
void p5_wait4_r4(ppu_context* ctx) { wait_step(ctx, 4, 4); }
void p5_wait1_r4(ppu_context* ctx) { wait_step(ctx, 4, 1); }
void p5_wait1_r3(ppu_context* ctx) { wait_step(ctx, 3, 1); }
