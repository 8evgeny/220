/*
 * Host-side performance-mode helper shared by gpu_server.c and bench_gpu.c.
 *
 * Header-only on purpose: the bridge build stays at two host C files and both
 * binaries parse OCLB_PERF_MODE / OCLB_GPU_SLOWDOWN / OCLB_SYNTH_DELAY_US in
 * exactly the same way.  No tracker, visualizer or production file is touched.
 *
 * Modes:
 *   OCLB_PERF_MODE=full  -> native RTX 5070 speed, NO synthetic delay (default)
 *   OCLB_PERF_MODE=mali  -> after each kernel, add the extra latency configured
 *                          by OCLB_GPU_SLOWDOWN and/or OCLB_SYNTH_DELAY_US
 *
 * Any slowdown env var is deliberately IGNORED in `full` mode, so stale
 * environment settings cannot silently alter functional-test timings.
 */
#ifndef GOEN220_OCL_GPU_BRIDGE_GPU_SERVER_H
#define GOEN220_OCL_GPU_BRIDGE_GPU_SERVER_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

typedef struct {
    double     factor;    /* OCLB_GPU_SLOWDOWN: multiplies measured kernel ms */
    long long  fixed_us;  /* OCLB_SYNTH_DELAY_US: absolute extra per kernel */
    int        mode_mali; /* OCLB_PERF_MODE parsed as "mali" */
    int        active;    /* 1 only in mali mode with a nonzero delay configured */
} oclb_perf_cfg;

/* Monotonic host wall clock, in milliseconds. */
static inline double oclb_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

/* Sleep for large waits, spin for sub-millisecond waits (nanosleep on a busy
 * host can overshoot by several hundred microseconds). */
static inline void oclb_nap_us(long long us)
{
    if (us <= 0)
        return;
    if (us >= 1000) {
        struct timespec req;
        req.tv_sec = (time_t)(us / 1000000);
        req.tv_nsec = (long)((us % 1000000) * 1000);
        while (nanosleep(&req, &req) == -1 && errno == EINTR)
            ;
    } else {
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        long long target = (long long)t0.tv_sec * 1000000000LL
                         + (long long)t0.tv_nsec + us * 1000LL;
        do {
            clock_gettime(CLOCK_MONOTONIC, &t1);
        } while ((long long)t1.tv_sec * 1000000000LL
               + (long long)t1.tv_nsec < target);
    }
}

/* Parse env once.  Logs the active mode exactly once per process:
 *   [bridge] perf_mode=full slowdown=off (native RTX 5070)
 *   [bridge] perf_mode=mali slowdown=factor=...,fixed=...us
 */
static inline void oclb_perf_init(oclb_perf_cfg *cfg)
{
    const char *mode = getenv("OCLB_PERF_MODE");
    const char *fs, *ds;

    memset(cfg, 0, sizeof(*cfg));
    cfg->mode_mali = mode && strcasecmp(mode, "mali") == 0;
    if (mode && !cfg->mode_mali && strcasecmp(mode, "full") != 0)
        fprintf(stderr, "[bridge] WARNING: unknown OCLB_PERF_MODE='%s' "
                        "(expected full|mali); using full\n", mode);

    fs = getenv("OCLB_GPU_SLOWDOWN");
    if (fs && *fs) {
        char *end = NULL;
        double f = strtod(fs, &end);
        if (end && *end == '\0' && f >= 1.0 && f <= 1e9)
            cfg->factor = f;
        else
            fprintf(stderr, "[bridge] WARNING: invalid OCLB_GPU_SLOWDOWN='%s' ignored\n", fs);
    }
    ds = getenv("OCLB_SYNTH_DELAY_US");
    if (ds && *ds) {
        char *end = NULL;
        long long d = strtoll(ds, &end, 10);
        if (end && *end == '\0' && d >= 0 && d <= 3600000000LL)
            cfg->fixed_us = d;
        else
            fprintf(stderr, "[bridge] WARNING: invalid OCLB_SYNTH_DELAY_US='%s' ignored\n", ds);
    }

    cfg->active = cfg->mode_mali && (cfg->factor > 1.0 || cfg->fixed_us > 0);
    if (cfg->active) {
        fprintf(stderr, "[bridge] perf_mode=mali slowdown=factor=%.4f,fixed=%lldus\n",
                cfg->factor, cfg->fixed_us);
    } else {
        int configured = cfg->factor > 1.0 || cfg->fixed_us > 0;
        fprintf(stderr, "[bridge] perf_mode=%s slowdown=off (%s)%s\n",
                cfg->mode_mali ? "mali" : "full",
                cfg->mode_mali ? "no delay configured" : "native RTX 5070",
                configured ? " [env slowdown ignored in this mode]" : "");
    }
}

/* Extra latency to add after a kernel that took native_ms on the RTX. */
static inline double oclb_perf_extra_ms(const oclb_perf_cfg *cfg, double native_ms)
{
    double extra;
    if (!cfg->active)
        return 0.0;
    extra = cfg->factor > 1.0 ? (cfg->factor - 1.0) * native_ms : 0.0;
    extra += (double)cfg->fixed_us / 1000.0;
    return extra > 0.0 ? extra : 0.0;
}

static inline void oclb_perf_delay(const oclb_perf_cfg *cfg, double native_ms)
{
    double extra = oclb_perf_extra_ms(cfg, native_ms);
    if (extra > 0.0)
        oclb_nap_us((long long)(extra * 1000.0 + 0.5));
}

#endif /* GOEN220_OCL_GPU_BRIDGE_GPU_SERVER_H */
