/*
 * ps3recomp game project -- game-specific hooks and overrides.
 *
 * main.cpp is the runner and is game-agnostic. This file is where a port puts
 * everything that is not: the PRX loading hook it must answer, overrides for
 * firmware functions the HLE library gets wrong for this title, and patches
 * over recompiled code.
 *
 * It starts out as the empty version of all of that, which is what a game with
 * no lifted PRX and no overrides needs.
 */

#include <cstdio>
#include <cstring>

#include "ps3emu/ps3types.h"
#include "ps3emu/error_codes.h"

/* ---------------------------------------------------------------------------
 * PRX loading
 *
 * main.cpp calls this once, after the lifted function table is registered and
 * vm_base is live, before the game runs. A title that lifts a real system PRX
 * -- libsre, which is cellSpurs and cellSync -- loads its image into guest RAM
 * here and registers its exports. Most ports never need to: the HLE library
 * answers those modules instead.
 * -----------------------------------------------------------------------*/

static void p5_bind_imports();
extern "C" void ps3_load_prx_modules(void)
{
    p5_bind_imports();
}

/* ---------------------------------------------------------------------------
 * Example: Override a specific NID
 *
 * The module system resolves function imports by NID.  To replace a default
 * HLE stub with custom logic, register your function at init time.
 * -----------------------------------------------------------------------*/

/*
 * Example: override cellGcmSetFlipMode (NID 0xA53D12AE) to force vsync.
 *
 *   static void my_cellGcmSetFlipMode(u32 mode)
 *   {
 *       printf("[hook] cellGcmSetFlipMode: forcing VSYNC (was %u)\n", mode);
 *       // Force vsync regardless of what the game requested
 *       cellGcmSetFlipMode(CELL_GCM_DISPLAY_VSYNC);
 *   }
 *
 * Then in your init code:
 *
 *   ps3::modules::override_nid(0xA53D12AE,
 *       reinterpret_cast<void*>(my_cellGcmSetFlipMode));
 */

/* ---------------------------------------------------------------------------
 * Example: Hook into module loading
 *
 * You can intercept cellSysmoduleLoadModule to perform custom actions
 * when a particular module is loaded.
 * -----------------------------------------------------------------------*/

/*
 *   static s32 my_loadmodule_hook(u16 id)
 *   {
 *       printf("[hook] Module 0x%04X loaded\n", id);
 *
 *       if (id == CELL_SYSMODULE_AUDIO) {
 *           // Perform custom audio backend initialization
 *           init_my_audio_backend();
 *       }
 *
 *       // Call the original implementation
 *       return cellSysmoduleLoadModule(id);
 *   }
 */

/* ---------------------------------------------------------------------------
 * Game-specific patches
 *
 * Sometimes you need to patch recompiled code at specific addresses.
 * Use the patch system to modify behavior without editing generated code.
 * -----------------------------------------------------------------------*/

/*
 *   // Skip an integrity check at guest address 0x00812FA0
 *   ps3::patches::nop_range(0x00812FA0, 0x00812FB0);
 *
 *   // Replace a function call with a direct return
 *   ps3::patches::force_return(0x009A1000, 0);  // return 0
 */

/* ===========================================================================
 * Persona 5 (BLES02247)
 * Imports whose names the toolkit's NID database lacks. NIDs recomputed from
 * the SDK names; most handlers already exist in libs/ and only need binding.
 * =========================================================================*/
#include <cstdint>
#include <cstdlib>
#include "ppu_recomp.h"
extern "C" {
extern uint8_t* vm_base;
void ps3_hle_register(uint32_t nid, const char* name, void* handler);
void ps3_hle_register_ctx(uint32_t nid, const char* name, void (*fn)(ppu_context*));
extern unsigned (*g_pad_port_buttons)(void);
unsigned p5_autoboot_buttons(void);
extern int (*g_lv2_usleep_hook)(uint32_t lr, uint64_t usec);
int spurs_jq_poll_wait(uint32_t us);
s32 UTF8toUCS2(const u8*, u16*);
s32 UCS2toUTF8(u16, u8*);
s32 UCS2stoUTF8s(const u16*, u32*, u8*, u32*);
}

/* Jobs run synchronously on the pushing thread, so a flush has nothing to order. */
static void p5_Port2PushFlush(ppu_context* ctx) { ctx->gpr[3] = 0; }

/* Short sleeps are polls for SPU jobs: use the time to run them. */
static int p5_usleep(uint32_t, uint64_t usec) { return usec > 0 && usec <= 100 && spurs_jq_poll_wait((uint32_t)usec); }

namespace {
struct P5Imports {
    static void bind()
    {
        g_lv2_usleep_hook = p5_usleep;
        g_pad_port_buttons = p5_autoboot_buttons;
        ps3_hle_register_ctx(0xBFEA28ABu, "cellSpursJobQueuePort2PushFlush", p5_Port2PushFlush);
        ps3_hle_register(0x28724522u, "UTF8toUCS2",   (void*)UTF8toUCS2);
        ps3_hle_register(0xA9A76FB8u, "UCS2toUTF8",   (void*)UCS2toUTF8);
        ps3_hle_register(0x2AD091C6u, "UCS2stoUTF8s", (void*)UCS2stoUTF8s);
    }
};
}
static void p5_bind_imports() { P5Imports::bind(); }
