/* Names the crash: exception, module+offset, registers and an unwound stack,
 * written straight to its own file so no buffering can lose it. */
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
extern unsigned char* vm_base;
static HANDLE s_f = INVALID_HANDLE_VALUE;
static volatile LONG s_in;
static LPTOP_LEVEL_EXCEPTION_FILTER s_prev;
static void out(const char* fmt, ...)
{
    char b[600]; va_list a; va_start(a, fmt); int n = vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (n < 0) return; if (n > (int)sizeof b - 1) n = sizeof b - 1;
    DWORD w; WriteFile(s_f, b, (DWORD)n, &w, NULL);
}
static void where(const char* tag, DWORD64 pc)
{
    HMODULE m = NULL; char p[MAX_PATH] = "?";
    if (pc && GetModuleHandleExA(6 /* FROM_ADDRESS | UNCHANGED_REFCOUNT */, (LPCSTR)pc, &m) && m) {
        GetModuleFileNameA(m, p, sizeof p); const char* s = strrchr(p, '\\');
        out("%s %s+0x%llX\r\n", tag, s ? s + 1 : p, (unsigned long long)(pc - (DWORD64)m));
    } else out("%s 0x%llX (no module)\r\n", tag, (unsigned long long)pc);
}
void p5_crash_dump(EXCEPTION_POINTERS* ep)
{
    if (InterlockedExchange(&s_in, 1)) { Sleep(3000); return; }
    const char* path = getenv("P5_CRASH_FILE");
    s_f = CreateFileA(path && *path ? path : "crash.txt", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    EXCEPTION_RECORD* r = ep->ExceptionRecord; CONTEXT c = *ep->ContextRecord;
    out("code 0x%08lX  thread %lu  vm_base %p  exe %p\r\n", r->ExceptionCode, GetCurrentThreadId(), (void*)vm_base, (void*)GetModuleHandleA(NULL));
    if (r->NumberParameters >= 2) out("access %llu at 0x%llX\r\n", (unsigned long long)r->ExceptionInformation[0], (unsigned long long)r->ExceptionInformation[1]);
    where("at", c.Rip);
    out("rax %llX rbx %llX rcx %llX rdx %llX\r\nrsi %llX rdi %llX rbp %llX rsp %llX\r\nr8 %llX r9 %llX r10 %llX r11 %llX\r\nr12 %llX r13 %llX r14 %llX r15 %llX\r\n",
        c.Rax, c.Rbx, c.Rcx, c.Rdx, c.Rsi, c.Rdi, c.Rbp, c.Rsp, c.R8, c.R9, c.R10, c.R11, c.R12, c.R13, c.R14, c.R15);
    SIZE_T got; unsigned char ib[16] = {0}; ReadProcessMemory(GetCurrentProcess(), (void*)c.Rip, ib, 16, &got);
    out("bytes"); for (int i = 0; i < 16; i++) out(" %02X", ib[i]); out("\r\n");
    { PWSTR d = NULL; HRESULT (WINAPI *g)(HANDLE, PWSTR*) = (void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription");
      if (g && SUCCEEDED(g(GetCurrentThread(), &d)) && d) out("thread name %ls\r\n", d); }
    for (int i = 0; i < 40 && c.Rip; i++) {
        DWORD64 base; PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, NULL);
        if (f) { PVOID h; DWORD64 e; RtlVirtualUnwind(0, base, c.Rip, f, &c, &h, &e, NULL); }
        else { DWORD64 ra = 0; if (!ReadProcessMemory(GetCurrentProcess(), (void*)c.Rsp, &ra, 8, &got)) break; c.Rip = ra; c.Rsp += 8; }
        where("  from", c.Rip);
    }
    CloseHandle(s_f);
}
static LONG WINAPI filt(EXCEPTION_POINTERS* ep) { p5_crash_dump(ep); return s_prev ? s_prev(ep) : EXCEPTION_CONTINUE_SEARCH; }
/* Installed after ps3_stdio's own filter, which is then called to flush the log. */
void p5_crash_install(void) { s_prev = SetUnhandledExceptionFilter(filt); }
#else
void p5_crash_install(void) {}
#endif
