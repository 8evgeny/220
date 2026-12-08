/*
 * bench_cpu.c -- portable, deterministic synthetic CPU benchmark.
 *
 * Purpose: give the host (x86) and the RK3588 target (aarch64) the SAME
 * fixed amount of work so their compute rates can be compared numerically.
 * This is a performance proxy only: it does not model any tracker algorithm.
 *
 * Design constraints:
 *   - C11 + POSIX.1-2008 clock_gettime(); builds with gcc and
 *     aarch64-linux-gnu-gcc without extra libraries (-lm not required).
 *   - Fixed iteration count; NO wall-clock calls inside the measured loop.
 *   - One op == one mixed integer/float block (see OPS_PER_BLOCK below).
 *   - Deterministic across architectures: unsigned wraparound only, no
 *     undefined shifts, no libm/transcendentals, FP_CONTRACT off (no FMA),
 *     no -ffast-math reassociation, single-chain volatile double accumulator.
 *   - Prints a 64-bit checksum so both builds can be verified to have done
 *     identical work before their ops/sec numbers are compared.
 *
 * Build (host):   gcc -O2 -std=c11 -ffp-contract=off -fno-fast-math \
 *                     -o bench_cpu bench_cpu.c
 * Build (arm64):  aarch64-linux-gnu-gcc <same flags> -o bench_cpu_arm64 bench_cpu.c
 * Run:            ./bench_cpu [ITERATIONS]     (or BENCH_ITERS=...)
 *
 * Output is machine readable:
 *   iters=... / elapsed_s=... / ops_per_sec=... / checksum=0x...
 */

#define _POSIX_C_SOURCE 200809L

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* GCC warns that it ignores this pragma; the build flags -ffp-contract=off
 * -fno-fast-math are what actually guarantee no FMA / no reassociation. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L && !defined(__GNUC__)
#pragma STDC FP_CONTRACT OFF
#endif

_Static_assert(sizeof(double) == 8, "bench requires IEEE-754 binary64");

/* One "op" in the reported rate is one iteration of the mixed block below:
 * 8 integer mixing operations + 6 double operations. */
#define OPS_PER_BLOCK 14u
#define DEFAULT_ITERS 20000000ULL

static double now_seconds(void)
{
#if defined(CLOCK_MONOTONIC)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
    }
#endif
    /* Last-resort portable fallback; still wall-clock, so SIGSTOP throttling
     * is visible in elapsed time. */
    clock_t c = clock();
    return (double)c / (double)CLOCKS_PER_SEC;
}

/*
 * The whole loop is one serial dependency chain per accumulator, so neither
 * the compiler nor the CPU is allowed to change the result by reordering.
 * The volatile double store forces strict FP evaluation order on every arch.
 */
static uint64_t run_work(uint64_t iters)
{
    uint64_t a = UINT64_C(0x9e3779b97f4a7c15);
    uint64_t b = UINT64_C(0xbf58476d1ce4e5b9);
    uint64_t c = UINT64_C(0x94d049bb133111eb);
    uint64_t d = UINT64_C(0xd1b54a32d192ed03);
    volatile double f = 1.0;

    for (uint64_t i = 0; i < iters; ++i) {
        /* Integer mix: xor/shift/multiply/add (4 values, 8 ops). */
        uint64_t x = a ^ (b << 13) ^ (c >> 7) ^ d;
        x ^= x >> 12;
        x *= UINT64_C(0xbf58476d1ce4e5b9);
        x ^= x >> 25;

        a = x ^ (a * UINT64_C(0x9e3779b97f4a7c15) + i);
        b = (b + (a >> 11)) * UINT64_C(0x94d049bb133111eb);
        c = (c ^ (b >> 9)) + (a << 17) + i;
        d = (d * UINT64_C(0xd6e8feb86659fd93)) ^ (c >> 23);

        /* Float mix: 6 binary64 ops, no libm, no FMA, no reassociation.
         * r >= 1.0 always -> no division by zero / subnormal corner cases. */
        double q = (double)(uint32_t)(a >> 16) * 0.5 + 1.0; /* 2 ops */
        double r = 1.0 + (double)(uint32_t)(b >> 16) / 3.0
                       + (double)(uint32_t)(c & 0xffffu) * 0.125; /* 3 ops */
        f = f * 1.0000001 + q / r
            - (double)(uint32_t)(d >> 40) * 0.0001; /* 3 ops, sticky store */
    }

    uint64_t sum = a ^ (b << 1) ^ (c >> 3) ^ (d << 7);
    double fv = f;
    uint64_t fbits;
    memcpy(&fbits, &fv, sizeof fbits); /* same endianness for double/uint64 */
    sum ^= fbits + UINT64_C(0x9e3779b97f4a7c15);
    return sum;
}

int main(int argc, char **argv)
{
    uint64_t iters = DEFAULT_ITERS;
    const char *env = getenv("BENCH_ITERS");

    if (argc > 1) {
        if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
            printf("usage: %s [ITERATIONS]\n"
                   "  ITERATIONS default: %llu (env BENCH_ITERS overrides default)\n"
                   "  one op = %u mixed integer/float operations\n",
                   argv[0], (unsigned long long)DEFAULT_ITERS, OPS_PER_BLOCK);
            return 0;
        }
        char *end = NULL;
        unsigned long long v = strtoull(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || v == 0) {
            fprintf(stderr, "bad iteration count: %s\n", argv[1]);
            return 2;
        }
        iters = (uint64_t)v;
    } else if (env != NULL) {
        char *end = NULL;
        unsigned long long v = strtoull(env, &end, 10);
        if (end != env && *end == '\0' && v != 0) {
            iters = (uint64_t)v;
        }
    }

    /* Cache warm-up; excluded from the timed region. */
    (void)run_work(1000);

    double t0 = now_seconds();
    uint64_t checksum = run_work(iters);
    double t1 = now_seconds();

    double elapsed = t1 - t0;
    if (elapsed <= 0.0) {
        fprintf(stderr, "clock did not advance\n");
        return 3;
    }

    double ops = (double)iters * (double)OPS_PER_BLOCK;
    printf("bench_cpu 1.0 (C11 deterministic mixed int/fp)\n");
    printf("iters=%" PRIu64 "\n", iters);
    printf("ops_per_block=%u\n", OPS_PER_BLOCK);
    printf("elapsed_s=%.9f\n", elapsed);
    printf("ops_total=%.0f\n", ops);
    printf("ops_per_sec=%.0f\n", ops / elapsed);
    printf("checksum=0x%016" PRIx64 "\n", checksum);
    return 0;
}
