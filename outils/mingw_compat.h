/* p5 port: gaps between mingw-w64 v11 headers and the Windows SDK the toolkit is written for. */
#pragma once
#ifndef RC_INVOKED
#include <time.h>
#ifndef TIME_UTC
#define TIME_UTC 1
#include <pthread_time.h>
static inline int p5_timespec_get(struct timespec* ts, int base)
{ return (base == TIME_UTC && clock_gettime(CLOCK_REALTIME, ts) == 0) ? base : 0; }
#define timespec_get p5_timespec_get
#endif
#include <stddef.h>
#include <wchar.h>
#ifdef __cplusplus
extern "C" {
#endif
long p5_SetThreadDescription(void* h, const wchar_t* d);
long p5_GetThreadDescription(void* h, wchar_t** d);
#ifdef __cplusplus
}
#endif
#define SetThreadDescription p5_SetThreadDescription
#define GetThreadDescription p5_GetThreadDescription
#ifndef __cplusplus
/* only for sources that include windows.h; expansion happens at the use site */
#define WriteRelease(p, v)   __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define WriteRelease64(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define ReadAcquire(p)       __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define ReadAcquire64(p)     __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define ReadNoFence(p)       __atomic_load_n((p), __ATOMIC_RELAXED)
#define WriteNoFence(p, v)   __atomic_store_n((p), (v), __ATOMIC_RELAXED)
#endif
#endif
