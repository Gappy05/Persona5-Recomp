/* P5_PROF=<file>: samples every thread of the game for 6 s each time F4 is
 * pressed (P5_PROF_NOW=<ms>: once, that long after launch), and writes the hottest addresses: where each
 * thread is, and, when that is outside the executable, the first return
 * address of ours on its stack. Addresses are the link-time ones. */
#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "ps3emu/ps3_ftrace.h"
volatile int g_p5_title;
typedef struct { uint64_t at, from; uint32_t tid, n; } Hit;
#define NH 65536
static Hit s_h[NH];
static uint64_t s_lo, s_hi;
static void add(uint32_t tid, uint64_t at, uint64_t from)
{
    uint64_t k = (at * 0x9E3779B97F4A7C15ull) ^ (from * 0xC2B2AE3D27D4EB4Full) ^ tid;
    for (uint32_t i = (uint32_t)(k >> 40) % NH, c = 0; c < NH; i = (i + 1) % NH, c++) {
        if (!s_h[i].n) { s_h[i].at = at; s_h[i].from = from; s_h[i].tid = tid; s_h[i].n = 1; return; }
        if (s_h[i].at == at && s_h[i].from == from && s_h[i].tid == tid) { s_h[i].n++; return; }
    }
}
static void prof(const char* path)
{
    HMODULE m = GetModuleHandle(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((char*)m + ((IMAGE_DOS_HEADER*)m)->e_lfanew);
    s_lo = (uint64_t)m + nt->OptionalHeader.BaseOfCode; s_hi = s_lo + nt->OptionalHeader.SizeOfCode;
    memset(s_h, 0, sizeof s_h);
    HANDLE th[128]; DWORD id[128]; int n = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 te; te.dwSize = sizeof te;
    if (Thread32First(snap, &te)) do {
        if (te.th32OwnerProcessID == GetCurrentProcessId() && te.th32ThreadID != GetCurrentThreadId() && n < 128) {
            HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
            if (h) { th[n] = h; id[n++] = te.th32ThreadID; } }
    } while (Thread32Next(snap, &te));
    CloseHandle(snap);
    FILETIME a, b, k0[128], u0[128], k1, u1;
    for (int i = 0; i < n; i++) GetThreadTimes(th[i], &a, &b, &k0[i], &u0[i]);
    extern unsigned long long g_rsx_vfa_jobs, g_rsx_vfa_drains, g_rsx_vfa_own; extern uint32_t g_rsx_engine_frame;
    const unsigned long long v0 = g_rsx_vfa_jobs, v1 = g_rsx_vfa_drains, v2 = g_rsx_vfa_own; const uint32_t fr = g_rsx_engine_frame;
    extern unsigned long long g_rsx_vf_here[4][2]; unsigned long long vh[4][2]; memcpy(vh, g_rsx_vf_here, sizeof vh);
    extern unsigned long long g_rsx_texhash[4]; extern void rsx_texhash_top(void); unsigned long long hx[4]; memcpy(hx, g_rsx_texhash, sizeof hx); rsx_texhash_top();
    const ULONGLONG t0 = GetTickCount64(); unsigned rounds = 0;
    while (GetTickCount64() - t0 < 6000) {
        for (int i = 0; i < n; i++) {
            static uint64_t stk[256]; SIZE_T got = 0;
            CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
            if (SuspendThread(th[i]) == (DWORD)-1) continue;
            const BOOL ok = GetThreadContext(th[i], &c);
            if (ok && !(c.Rip >= s_lo && c.Rip < s_hi)) ReadProcessMemory(GetCurrentProcess(), (void*)c.Rsp, stk, sizeof stk, &got);
            ResumeThread(th[i]);
            if (!ok) continue;
            if (c.Rip >= s_lo && c.Rip < s_hi) add(id[i], c.Rip, 0);
            else { uint64_t f = 0; for (SIZE_T q = 0; q < got / 8 && !f; q++) if (stk[q] >= s_lo && stk[q] < s_hi) f = stk[q]; add(id[i], c.Rip, f); }
        }
        rounds++; Sleep(1);
    }
    FILE* f = fopen(path, "wb");
    if (!f) return;
    { const double k = g_rsx_engine_frame - fr ? g_rsx_engine_frame - fr : 1;
      fprintf(stderr, "[prof] %.0f frames; a frame: %.0f draws left to the vertex thread, %.1f waits, %.1f done by the waiter\n", k, (g_rsx_vfa_jobs - v0) / k, (g_rsx_vfa_drains - v1) / k, (g_rsx_vfa_own - v2) / k);
      fprintf(stderr, "[prof] textures hashed a frame: %.1f whole, %.0f KB; %.1f pages, %.0f KB\n", (g_rsx_texhash[0] - hx[0]) / k, (g_rsx_texhash[1] - hx[1]) / k / 1024, (g_rsx_texhash[2] - hx[2]) / k, (g_rsx_texhash[3] - hx[3]) / k / 1024); rsx_texhash_top();
      #define VH(i) (g_rsx_vf_here[i][0] - vh[i][0]) / k, (g_rsx_vf_here[i][1] - vh[i][1]) / k
      fprintf(stderr, "[prof] converted by the walker, draws/vertices a frame: small runs %.0f/%.0f, runs it has to %.0f/%.0f, other indexed %.0f/%.0f, arrays %.0f/%.0f\n", VH(0), VH(1), VH(2), VH(3)); }
    fprintf(f, "rounds %u base %llX\n", rounds, (unsigned long long)(uintptr_t)m);
    for (int i = 0; i < n; i++) { GetThreadTimes(th[i], &a, &b, &k1, &u1);
        #define T(x) (((ULONGLONG)(x).dwHighDateTime << 32 | (x).dwLowDateTime) / 10000ull)
        fprintf(f, "thread %lu user %llu ms kernel %llu ms\n", id[i], T(u1) - T(u0[i]), T(k1) - T(k0[i])); }
    for (int i = 0; i < NH; i++) if (s_h[i].n) {
        char mod[260] = "exe"; uint64_t off = s_h[i].at; 
        if (!(off >= s_lo && off < s_hi)) { HMODULE mm = 0; GetModuleHandleExA(6, (LPCSTR)s_h[i].at, &mm); GetModuleFileNameA(mm, mod, sizeof mod); off -= (uint64_t)mm; const char* e = strrchr(mod, '\\'); if (e) memmove(mod, e + 1, strlen(e)); }
        fprintf(f, "%u %u %s %llX %llX\n", s_h[i].n, s_h[i].tid, mod, (unsigned long long)off, (unsigned long long)s_h[i].from); }
    fclose(f); fprintf(stderr, "[prof] written\n");
    for (int i = 0; i < n; i++) CloseHandle(th[i]);
}
static DWORD WINAPI prof_thread(LPVOID path)
{
    if (getenv("P5_PROF_NOW")) { Sleep(atoi(getenv("P5_PROF_NOW"))); prof((const char*)path); return 0; }
    extern volatile int g_jq_dump_now;   /* F5: SPURS_JQ_FRAMEDUMP, one frame's jobs, and RSX_CAPTURE */
    extern volatile int g_jql_active;   /* F6 / F7: one job lane less / more */
    extern int g_rsx_vfetch_thread;      /* F9: vertex threads, 0 to 3 */
    extern volatile int g_rsx_vcache_off;   /* F8: the vertex cache off / on */
    for (;; Sleep(20)) {
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        /* F11: PS3_FTRACE's window starts now (give it a start that never comes: 1000000:1:<file>) */
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F11) & 0x8000) && g_ps3_ft.on == 2 && !g_ps3_ft.n) {
            const uint64_t len = g_ps3_ft.end - g_ps3_ft.start, now = ps3_ft_now(); g_ps3_ft.end = now + len; g_ps3_ft.start = now; Sleep(400); }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F9) & 0x8000)) { g_rsx_vfetch_thread = (g_rsx_vfetch_thread + 1) % 4; Sleep(400); }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F8) & 0x8000)) { g_rsx_vcache_off ^= 1; Sleep(400); }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F6) & 0x8000)) { if (g_jql_active > 1) g_jql_active--; Sleep(400); }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F7) & 0x8000)) { if (g_jql_active < 10) g_jql_active++; Sleep(400); }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F5) & 0x8000)) {
            const char* e = getenv("RSX_CAPTURE_TRIGGER"); FILE* f = e ? fopen(e, "wb") : NULL; if (f) fclose(f);
            g_jq_dump_now = 1; Sleep(1000);
        }
        if (pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F4) & 0x8000)) prof((const char*)path);
    }
}
__attribute__((constructor)) static void init(void)
{ const char* e = getenv("P5_PROF"); if (e && *e) CloseHandle(CreateThread(NULL, 0, prof_thread, (LPVOID)e, 0, NULL)); }
#else
volatile int g_p5_title;
#endif
