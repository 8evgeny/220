// ─────────────────────────────────────────────────────────────────────────────
// gpu_sweep — 7-metric harness contract sweep on NVIDIA RTX 5070.
// One thread = one parameter combination, 3 SETPOS moves, both plant variants.
// NEW FILES ONLY. No board, no run_all.sh, no graphify update, no commit.
// Cross-check GPU/CPU must say MATCH before any recommendation is printed.
// ─────────────────────────────────────────────────────────────────────────────
#include "gsp_sweep_core.h"
#include <cuda_runtime.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace gsweep;

struct DevResult {
    float perpDev, perpBrakeMax, finalErr, over, tv, pathRatio, drift, score;
    int   perpRise, dzFlips, cmdFlips, errFlips;
    int   metricFails, antiFails, fails;  // fails = metricFails + antiFails
    bool  hardOk;
};

__global__ void sweepKernel(const Params *__restrict__ params,
                            DevResult *__restrict__ out,
                            int n, PlantCfg cfg)
{
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= n) return;
    const SweepResult r = evaluate(params[i], cfg);
    DevResult d;
    d.perpDev = r.perpDev; d.perpBrakeMax = r.perpBrakeMax;
    d.finalErr = r.finalErr; d.over = r.over; d.tv = r.tv;
    d.pathRatio = r.pathRatio; d.drift = r.drift;
    d.perpRise = r.perpRise; d.dzFlips = r.dzFlips;
    d.cmdFlips = r.cmdFlips; d.errFlips = r.errFlips;
    d.metricFails = metricFails(r); d.antiFails = antiFails(r);
    d.fails = d.metricFails + d.antiFails;
    d.score = scoreOf(r); d.hardOk = (d.fails == 0);
    out[i] = d;
}

struct Entry { Params p; DevResult r; };

static bool g_crossCheckFailed = false;
static int  g_totalCand = 0, g_fullPass = 0;
static int  g_bestFails = 1000;
static float g_bestScoreAtMinFails = 1e30f;
static Params g_bestParams{5, 0, 0.5f, 0.5f};
static PlantCfg g_bestPlant = fittedPlant();
static float g_minPerp = 1e30f, g_minOver = 1e30f, g_minDrift = 1e30f;

static void check(cudaError_t e, const char *what)
{
    if (e != cudaSuccess) {
        std::fprintf(stderr, "[gpu_sweep] CUDA error at %s: %s\n",
                     what, cudaGetErrorString(e));
        std::exit(2);
    }
}
static double msSince(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
}

// 7-parameter grid from the task: tauH, settleKpMul, settleKdMul, kCcKi,
// C, ffGain, brakeMargin.  Approach gains are a preset, not swept here.
static std::vector<Params> buildGrid(float approachKp, float approachKd)
{
    std::vector<Params> v;
    for (float tauH = 0.04f; tauH <= 0.12f + 1e-4f; tauH += 0.02f)
        for (float skp = 0.25f; skp <= 0.50f + 1e-4f; skp += 0.05f)
            for (float skd = 1.0f; skd <= 5.0f + 1e-4f; skd += 0.5f)
                for (float ki = 1.5f; ki <= 3.0f + 1e-4f; ki += 0.25f)
                    for (float C = 0.0f; C <= 0.5f + 1e-4f; C += 0.1f)
                        for (float ff = 0.3f; ff <= 1.0f + 1e-4f; ff += 0.1f)
                            for (float bm = 0.3f; bm <= 0.8f + 1e-4f; bm += 0.1f) {
                                Params p{approachKp, approachKd, C, ff};
                                p.tauH = tauH; p.settleKpMul = skp;
                                p.settleKdMul = skd; p.kCcKi = ki;
                                p.brakeMargin = bm;
                                v.push_back(p);
                            }
    return v;
}

static DevResult hostEval(Params p, PlantCfg cfg)
{
    const SweepResult r = evaluate(p, cfg);
    DevResult d;
    d.perpDev = r.perpDev; d.perpBrakeMax = r.perpBrakeMax;
    d.finalErr = r.finalErr; d.over = r.over; d.tv = r.tv;
    d.pathRatio = r.pathRatio; d.drift = r.drift;
    d.perpRise = r.perpRise; d.dzFlips = r.dzFlips;
    d.cmdFlips = r.cmdFlips; d.errFlips = r.errFlips;
    d.metricFails = metricFails(r); d.antiFails = antiFails(r);
    d.fails = d.metricFails + d.antiFails;
    d.score = scoreOf(r); d.hardOk = (d.fails == 0);
    return d;
}

static const char *yesNo(bool b) { return b ? "YES" : "no"; }

static void printRow(const char *tag, const Params &p, const DevResult &d)
{
    std::printf("  %-9s Kp=%4.1f Kd=%4.1f tauH=%.2f skp=%.2f skd=%.2f "
                "ki=%.2f C=%.2f ff=%.2f bm=%.2f | perp=%6.3f dZ=%2d "
                "fErr=%5.3f over=%5.3f errF=%2d cmdF=%2d drift=%5.3f "
                "TV=%6.1f pRise=%3d path=%4.2f | mF=%d aF=%d score=%9.2f %s\n",
                tag, p.kp, p.kd, p.tauH, p.settleKpMul, p.settleKdMul,
                p.kCcKi, p.C, p.ff, p.brakeMargin,
                d.perpDev, d.dzFlips, d.finalErr, d.over, d.errFlips,
                d.cmdFlips, d.drift, d.tv, d.perpRise, d.pathRatio,
                d.metricFails, d.antiFails, d.score, yesNo(d.hardOk));
}

static void printHeader(const char *title)
{
    std::printf("\n════════════════════════════════════════════════════════════════════\n");
    std::printf("  %s\n", title);
    std::printf("  7 HARD harness gates (NOT raised): perp<=0.6 dZ<=2 "
                "finalErr<=0.6 over<=1.0(E2E)/5.0(large) errFlip<=2 "
                "cmdFlip<=2 drift<=0.1 TV<=80; + anti-cheat path>=0.90 pRise<=3\n");
}

static bool byFails(const Entry &a, const Entry &b)
{
    return a.r.metricFails != b.r.metricFails
         ? a.r.metricFails < b.r.metricFails : a.r.score < b.r.score;
}
static bool byScore(const Entry &a, const Entry &b) { return a.r.score < b.r.score; }
static bool byDrift(const Entry &a, const Entry &b) { return a.r.drift < b.r.drift; }
static bool byErrFlips(const Entry &a, const Entry &b)
{
    return a.r.errFlips < b.r.errFlips;
}
static bool landingOk(const Entry &x)
{
    return x.r.finalErr <= kThFinal && x.r.pathRatio >= kMinPathRatio;
}

static void printRanking(const char *title, const std::vector<Params> &grid,
                         const std::vector<DevResult> &res,
                         bool (*less)(const Entry &, const Entry &),
                         bool (*filter)(const Entry &))
{
    std::vector<Entry> e;
    e.reserve(grid.size());
    for (std::size_t i = 0; i < grid.size(); ++i) {
        Entry x{grid[i], res[i]};
        if (!filter || filter(x)) e.push_back(x);
    }
    std::sort(e.begin(), e.end(), less);
    std::printf("  %s (eligible=%zu):\n", title, e.size());
    for (int i = 0; i < 10 && i < (int)e.size(); ++i) {
        char tag[24];
        std::snprintf(tag, sizeof(tag), "#%02d", i + 1);
        printRow(tag, e[i].p, e[i].r);
    }
}

static void printTop10(const std::vector<Params> &grid,
                       const std::vector<DevResult> &res)
{
    int passes = 0;
    for (const DevResult &d : res) if (d.fails == 0) ++passes;
    std::printf("  candidates=%zu, full-contract-pass(fails=0)=%d\n",
                grid.size(), passes);
    printRanking("TOP-10 by number of 8-metric fails (then score)",
                 grid, res, byFails, nullptr);
    printRanking("TOP-10 by weighted score", grid, res, byScore, nullptr);
    printRanking("TOP-10 by errFlips (landing gate)", grid, res, byErrFlips, landingOk);
    printRanking("TOP-10 by drift (landing gate)", grid, res, byDrift, landingOk);
}

int main(int argc, char **argv)
{
    bool quick = false;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--quick") quick = true;

    int device = 0;
    check(cudaGetDevice(&device), "cudaGetDevice");
    struct cudaDeviceProp prop;
    check(cudaGetDeviceProperties(&prop, device), "cudaGetDeviceProperties");
    std::printf("[gpu_sweep] GPU: %s (sm_%d.%d, %d SMs, CUDA runtime %d)\n",
                prop.name, prop.major, prop.minor,
                prop.multiProcessorCount, CUDART_VERSION);

    const PlantCfg plants[2] = {fittedPlant(), measuredPlant()};
    const char *plantNames[2] = {
        "fitted 25 rad/s (4 Hz), zeta=0.30",
        "in-service 12.5 Hz, zeta=0.02 (DISCLOSED, not applied)"};

    // Production reference in the new model: Kp5/Kd0, C=0.5, Kff=0.5,
    // no braking (brakeMargin irrelevant when tauH defaults are used).
    const Params ref{5.0f, 0.0f, 0.5f, 0.5f};

    double cpuBuildMs = 0.0, cpuRefMs = 0.0, cpuSortMs = 0.0;
    auto cpuAll = std::chrono::steady_clock::now();
    auto tBuild = std::chrono::steady_clock::now();
    std::vector<Params> gA = buildGrid(2.0f, 6.0f);   // autotune preset
    std::vector<Params> gB = buildGrid(5.0f, 0.0f);   // production preset
    if (quick) {
        std::vector<Params> qa, qb;
        for (const Params &p : gA)
            if (p.tauH <= 0.06f && p.settleKpMul <= 0.30f &&
                p.settleKdMul <= 1.5f && p.kCcKi <= 1.75f &&
                p.C <= 0.1f && p.ff <= 0.4f && p.brakeMargin <= 0.4f)
                qa.push_back(p);
        for (const Params &p : gB)
            if (p.tauH <= 0.06f && p.settleKpMul <= 0.30f &&
                p.settleKdMul <= 1.5f && p.kCcKi <= 1.75f &&
                p.C <= 0.1f && p.ff <= 0.4f && p.brakeMargin <= 0.4f)
                qb.push_back(p);
        gA = qa; gB = qb;
    }
    cpuBuildMs += msSince(tBuild);

    auto tRef = std::chrono::steady_clock::now();
    DevResult refHost[2];
    for (int pl = 0; pl < 2; ++pl) refHost[pl] = hostEval(ref, plants[pl]);
    cpuRefMs += msSince(tRef);

    double gpuKernelMs = 0.0, gpuCopyMs = 0.0, gpuTotalMs = 0.0;

    auto runGrid = [&](const char *stage, const std::vector<Params> &grid,
                       PlantCfg cfg, int pl) {
        const int n = (int)grid.size();
        Params *dP = nullptr;
        DevResult *dR = nullptr;
        check(cudaMalloc(&dP, sizeof(Params) * (std::size_t)n), "malloc params");
        check(cudaMalloc(&dR, sizeof(DevResult) * (std::size_t)n), "malloc results");
        std::vector<DevResult> res((std::size_t)n);

        cudaEvent_t c0, c1, k0, k1;
        check(cudaEventCreate(&c0), "event"); check(cudaEventCreate(&c1), "event");
        check(cudaEventCreate(&k0), "event"); check(cudaEventCreate(&k1), "event");
        check(cudaEventRecord(c0), "record");
        check(cudaMemcpy(dP, grid.data(), sizeof(Params) * (std::size_t)n,
                         cudaMemcpyHostToDevice), "H2D");
        check(cudaEventRecord(c1), "record");
        check(cudaEventSynchronize(c1), "sync");
        float tH2D = 0.0f;
        check(cudaEventElapsedTime(&tH2D, c0, c1), "elapsed");

        const int threads = 128;
        const int blocks = (n + threads - 1) / threads;
        check(cudaEventRecord(k0), "record");
        sweepKernel<<<blocks, threads, 0, 0>>>(dP, dR, n, cfg);
        check(cudaGetLastError(), "launch");
        check(cudaEventRecord(k1), "record");
        check(cudaEventSynchronize(k1), "sync");
        float tKernel = 0.0f;
        check(cudaEventElapsedTime(&tKernel, k0, k1), "elapsed");

        check(cudaEventRecord(c0), "record");
        check(cudaMemcpy(res.data(), dR, sizeof(DevResult) * (std::size_t)n,
                         cudaMemcpyDeviceToHost), "D2H");
        check(cudaEventRecord(c1), "record");
        check(cudaEventSynchronize(c1), "sync");
        float tD2H = 0.0f;
        check(cudaEventElapsedTime(&tD2H, c0, c1), "elapsed");

        gpuKernelMs += tKernel;
        gpuCopyMs += tH2D + tD2H;
        gpuTotalMs += tH2D + tKernel + tD2H;

        char title[256];
        std::snprintf(title, sizeof(title), "%s | plant %d: %s | n=%d, "
                      "blocks=%d, kernel=%.1f ms, H2D+D2H=%.1f ms",
                      stage, pl + 1, plantNames[pl], n, blocks, tKernel, tH2D + tD2H);
        printHeader(title);
        printRow("REF(prod)", ref, refHost[pl]);

        // GPU/CPU reference replay with identical Params/Cfg/reset/tick index.
        {
            Params *dOne = nullptr; DevResult *dOneR = nullptr;
            check(cudaMalloc(&dOne, sizeof(Params)), "malloc ref");
            check(cudaMalloc(&dOneR, sizeof(DevResult)), "malloc ref");
            check(cudaMemcpy(dOne, &ref, sizeof(Params), cudaMemcpyHostToDevice), "ref H2D");
            sweepKernel<<<1, 1>>>(dOne, dOneR, 1, cfg);
            check(cudaGetLastError(), "ref launch");
            DevResult gd;
            check(cudaMemcpy(&gd, dOneR, sizeof(DevResult),
                             cudaMemcpyDeviceToHost), "ref D2H");
            float maxDiff = 0.0f;
            const float a1[] = {gd.perpDev, gd.finalErr, gd.over, gd.tv,
                                gd.drift, gd.perpBrakeMax, gd.score};
            const float a2[] = {refHost[pl].perpDev, refHost[pl].finalErr,
                                refHost[pl].over, refHost[pl].tv,
                                refHost[pl].drift, refHost[pl].perpBrakeMax,
                                refHost[pl].score};
            for (int i = 0; i < 7; ++i)
                maxDiff = fmaxf(maxDiff, fabsf(a1[i] - a2[i]));
            const int intDelta = abs(gd.perpRise - refHost[pl].perpRise) +
                                 abs(gd.dzFlips - refHost[pl].dzFlips) +
                                 abs(gd.cmdFlips - refHost[pl].cmdFlips) +
                                 abs(gd.errFlips - refHost[pl].errFlips) +
                                 abs(gd.fails - refHost[pl].fails) +
                                 (gd.hardOk != refHost[pl].hardOk ? 1000 : 0);
            const bool match = (maxDiff <= 1e-4f && intDelta == 0);
            std::printf("  GPU/CPU ref: GPU[perp=%.6f over=%.6f fErr=%.6f drift=%.6f "
                        "errF=%d cmdF=%d] CPU[perp=%.6f over=%.6f fErr=%.6f "
                        "drift=%.6f errF=%d cmdF=%d] | max|dFloat|=%.4g dInt=%d\n",
                        gd.perpDev, gd.over, gd.finalErr, gd.drift,
                        gd.errFlips, gd.cmdFlips, refHost[pl].perpDev,
                        refHost[pl].over, refHost[pl].finalErr, refHost[pl].drift,
                        refHost[pl].errFlips, refHost[pl].cmdFlips, maxDiff, intDelta);
            std::printf("  GPU/CPU reference cross-check: %s "
                        "(max|dFloat|=%.4g <= 1e-4, integer delta=%d)\n",
                        match ? "MATCH" : "MISMATCH", maxDiff, intDelta);
            if (!match) g_crossCheckFailed = true;
            check(cudaFree(dOne), "free ref"); check(cudaFree(dOneR), "free ref");
        }

        auto tSort = std::chrono::steady_clock::now();
        printTop10(grid, res);
        g_totalCand += n;
        for (std::size_t i = 0; i < grid.size(); ++i) {
            const DevResult &d = res[i];
            if (d.metricFails == 0 && d.antiFails == 0) ++g_fullPass;
            if (d.metricFails < g_bestFails ||
                (d.metricFails == g_bestFails && d.score < g_bestScoreAtMinFails)) {
                g_bestFails = d.metricFails;
                g_bestScoreAtMinFails = d.score;
                g_bestParams = grid[i];
                g_bestPlant = cfg;
            }
            if (d.finalErr <= kThFinal && d.pathRatio >= kMinPathRatio) {
                g_minPerp = fminf(g_minPerp, d.perpDev);
                g_minOver = fminf(g_minOver, d.over);
                g_minDrift = fminf(g_minDrift, d.drift);
            }
        }
        cpuSortMs += msSince(tSort);

        check(cudaEventDestroy(c0), "event"); check(cudaEventDestroy(c1), "event");
        check(cudaEventDestroy(k0), "event"); check(cudaEventDestroy(k1), "event");
        check(cudaFree(dP), "free"); check(cudaFree(dR), "free");
    };

    for (int pl = 0; pl < 2; ++pl)
        runGrid("STAGE A (approach Kp=2/Kd=6, 7 knobs)", gA, plants[pl], pl);
    for (int pl = 0; pl < 2; ++pl)
        runGrid("STAGE B (approach Kp=5/Kd=0, 7 knobs)", gB, plants[pl], pl);

    const double cpuTotalMs = msSince(cpuAll);
    std::printf("\n════════════════ TIMING ════════════════\n");
    std::printf("  CPU stage (grid %.1f ms + reference replay %.1f ms + "
                "sort/print %.1f ms; wall %.1f ms)\n",
                cpuBuildMs, cpuRefMs, cpuSortMs, cpuTotalMs);
    std::printf("  GPU kernels (4 stage + 4 reference): %.1f ms | "
                "H2D+D2H: %.1f ms | GPU wall: %.1f ms\n",
                gpuKernelMs, gpuCopyMs, gpuTotalMs);
    std::printf("  evaluated: %zu + %zu x 2 plants = %zu thread-runs\n",
                gA.size(), gB.size(), 2 * (gA.size() + gB.size()));
    std::printf("  CROSS-CHECK: %s\n",
                g_crossCheckFailed ? "MISMATCH — rankings NOT reliable"
                                   : "MATCH — GPU reproduces the CPU replay");
    std::printf("  FULL CONTRACT (all 7 metrics + TV + anti-cheat): "
                "fails=0 count=%d / %d\n", g_fullPass, g_totalCand);
    std::printf("  BEST (minimum 8-metric fails=%d, score=%.2f): Kp=%.1f Kd=%.1f "
                "tauH=%.2f skp=%.2f skd=%.2f ki=%.2f C=%.2f ff=%.2f bm=%.2f "
                "on %s\n", g_bestFails, g_bestScoreAtMinFails,
                g_bestParams.kp, g_bestParams.kd, g_bestParams.tauH,
                g_bestParams.settleKpMul, g_bestParams.settleKdMul,
                g_bestParams.kCcKi, g_bestParams.C, g_bestParams.ff,
                g_bestParams.brakeMargin,
                (g_bestPlant.wn < 30.0f) ? "fitted plant" : "12.5 Hz plant");
    std::printf("  MIN under landing gate: perp=%.3f over=%.3f drift=%.3f\n",
                g_minPerp, g_minOver, g_minDrift);
    if (!g_crossCheckFailed) {
        std::printf("\n  RECOMMENDATION ONLY — deterministic MODEL, not the board. "
                    "No production PASS is claimed. Validate on HW per runbook.\n");
    } else {
        std::printf("\n  NO RECOMMENDATION: cross-check MISMATCH.\n");
    }
    return 0;
}
