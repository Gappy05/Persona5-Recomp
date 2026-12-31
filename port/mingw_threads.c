/* SetThreadDescription/GetThreadDescription are Windows 10 1607+ and absent from the mingw import library. */
#ifdef _WIN32
#undef SetThreadDescription
#undef GetThreadDescription
#include <windows.h>
typedef HRESULT (WINAPI *set_fn)(HANDLE, PCWSTR);
typedef HRESULT (WINAPI *get_fn)(HANDLE, PWSTR*);
long p5_SetThreadDescription(void* h, const wchar_t* d)
{ set_fn f = (set_fn)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription"); return f ? f(h, d) : E_NOTIMPL; }
long p5_GetThreadDescription(void* h, wchar_t** d)
{ get_fn f = (get_fn)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription"); if (d) *d = 0; return f ? f(h, d) : E_NOTIMPL; }
/* Recent mingw-w64 headers declare both as dllimport, which the rename in
 * mingw_compat.h turns into references to these import pointers. */
void* const __imp_p5_SetThreadDescription = (void*)p5_SetThreadDescription;
void* const __imp_p5_GetThreadDescription = (void*)p5_GetThreadDescription;
#endif
