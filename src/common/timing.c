// ============================================================
// timing.c
// ============================================================
#include "timing.h"

#include <time.h>

#if defined(__APPLE__)
#include <mach/mach_time.h>
#endif

static uint64_t g_frame = 0;
static double   g_last  = 0.0;
static float    g_dt    = 0.0f;

double ffvn_now_s(void) {
#if defined(__APPLE__)
    static mach_timebase_info_data_t tb;
    static int inited = 0;
    if (!inited) { mach_timebase_info(&tb); inited = 1; }
    uint64_t t = mach_absolute_time();
    long double ns = (long double)t * (long double)tb.numer / (long double)tb.denom;
    return (double)(ns / 1e9L);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}

double ffvn_now_ms(void) { return ffvn_now_s() * 1000.0; }

uint64_t ffvn_frame_id(void) { return g_frame; }

uint64_t ffvn_frame_tick(void) {
    double now = ffvn_now_s();
    if (g_last > 0.0) {
        float d = (float)(now - g_last);
        if (d < 0.f)     d = 0.f;
        if (d > 0.25f)   d = 0.25f;   // app bị treo / resume
        g_dt = d;
    } else {
        g_dt = 1.0f / 60.0f;
    }
    g_last = now;
    return ++g_frame;
}

float ffvn_dt(void) { return g_dt > 0.f ? g_dt : (1.0f / 60.0f); }
