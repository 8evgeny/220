// ─────────────────────────────────────────────────────────────────────────────
// gpu_sweep: shared HOST/DEVICE emulation core — 7 HARNESS METRICS + TV.
//
// NEW FILES ONLY (Software/tests/gpu_sweep/). Production / integration / QML
// untouched, no board, no run_all.sh, no graphify update.
//
// Plant: exactly gsp_plant_sim.h — dt=20 ms, 5-tick FIFO delay, tau=0.06 s,
// semi-implicit resonance (fitted 25 rad/s zeta=0.30 AND the disclosed
// 12.5 Hz / zeta=0.02 claim), quantum 0.00067 deg, bias +0.627131/-0.307684
// deg/s at the sink, +/-30 deg/s clamp, dir=+1.
//
// Controller: S-profile -> profileError -> 2-DOF PID (P on error, D on
// measurement with beta=0.6, tau_d=0.05) -> 0.75*dt*Kp damping + pitch Td=0.10
// s -> Kff velocity FF -> Koren cross-coupling with PI integral (C + kCcKi/s)
// -> slew 30 -> profile FF v_ref/G(0), G(0)=2 -> sign inversion -> CONTROL_SPEED.
// A COMMON SIGMA filter (one tauH shared by both axes) smooths the velocity
// observer and the settle-phase command.
//
// Two-phase braking: latch settle when remaining 2-D distance <=
// |v_virtual|*(tau_brake+L_delay) + brakeMargin; then Kp*=settleKpMul,
// base Kd*=settleKdMul.
//
// METRICS from integration/test_large_move.cpp (thresholds NOT raised):
//   perp<=0.6, dZflip<=2, finalErr<=0.6, over<=1.0(E2E)/5.0(large_move),
//   errFlips<=2 (deadband 0.002 deg, 3 s hold), cmdFlips<=2 (deadband 0.05),
//   drift<=0.1 deg/s (OLS slope of actual angle in hold), TV<=80.
// ─────────────────────────────────────────────────────────────────────────────
#ifndef GOEN220_GPU_SWEEP_CORE_H
#define GOEN220_GPU_SWEEP_CORE_H

#include <cmath>

#ifndef __CUDACC__
#define __host__
#define __device__
#define __forceinline__
#endif

namespace gsweep {

constexpr float kDt        = 0.02f;
constexpr float kTauBrake  = 0.06f;
constexpr float kDelayS    = 0.10f;      // 5 ticks x 20 ms
constexpr float kOutLim    = 20.0f;
constexpr float kSlew      = 30.0f;
constexpr float kCmdLim    = 30.0f;
constexpr float kBiasY     = 0.627131f;
constexpr float kBiasP     = -0.307684f;
constexpr float kQuant     = 0.00067f;
constexpr int   kDelay     = 5;
constexpr float kG0        = 2.0f;
constexpr float kTLead     = 0.04f;
constexpr float kTauD      = 0.05f;
constexpr float kBeta2Dof  = 0.6f;
constexpr float kTdPitch   = 0.10f;
constexpr float kVmax      = 20.0f;
constexpr float kAmax      = 200.0f;
constexpr float kJmax      = 600.0f;
constexpr int   kMaxTicks  = 2400;
constexpr int   kTailTicks = 150;

constexpr float kErrFlipDb = 0.002f;     // 3 x telemetry quantum
constexpr float kCmdFlipDb = 0.05f;
constexpr float kDzDb      = 0.002f;

// Hard thresholds — never raised.
constexpr float kThPerp    = 0.6f;
constexpr int   kThDzFlip  = 2;
constexpr float kThFinal   = 0.6f;
constexpr float kThOverE2E = 1.0f;
constexpr float kThOverLg  = 5.0f;
constexpr int   kThErrFlip = 2;
constexpr int   kThCmdFlip = 2;
constexpr float kThDrift   = 0.1f;
constexpr float kThTV      = 80.0f;
constexpr int   kThPerpRise = 3;         // model-only extra gate
constexpr float kMinPathRatio = 0.90f;   // anti-immobility

// Extra fields have defaults so older aggregate initialisers still compile.
struct Params {
    float kp;            // approach Kp (both axes)
    float kd;            // approach base Kd (both axes)
    float C;             // Koren P gain
    float ff;            // tracker velocity FF gain Kff
    float tauH        = 0.06f;  // COMMON SIGMA tau, s (0.04..0.12)
    float settleKpMul = 0.40f;  // settle Kp multiplier (0.25..0.5)
    float settleKdMul = 2.00f;  // settle Kd multiplier (1..5)
    float kCcKi       = 2.00f;  // cross-coupling integral gain (1.5..3)
    float brakeMargin = 0.50f;  // deg added to |v|*(tau+L) (0.3..0.8)
};

struct PlantCfg {
    float wn, zeta, tau;
    float biasY, biasP, quant, cmdLim;
    int delay;
    bool resonance;
};

__host__ __device__ inline PlantCfg fittedPlant()
{
    return PlantCfg{25.0f, 0.30f, 0.06f, kBiasY, kBiasP, kQuant, kCmdLim, kDelay, true};
}
__host__ __device__ inline PlantCfg measuredPlant()
{
    const float wn = 2.0f * 3.14159265358979323846f * 12.5f;
    return PlantCfg{wn, 0.02f, 0.06f, kBiasY, kBiasP, kQuant, kCmdLim, kDelay, true};
}

__host__ __device__ inline float clampf(float v, float lo, float hi)
{
    return fminf(fmaxf(v, lo), hi);
}
__host__ __device__ inline float signOfF(float v, float db)
{
    return (v > db) ? 1.0f : ((v < -db) ? -1.0f : 0.0f);
}

// ── S-profile (MotionProfile port) ─────────────────────────────────────────
struct Profile {
    float start, target;
    float jerk, Tj, Tacc, Tv, T, aPeak, vPeak, v1, q1, v2, q2, qAcc;
    bool valid;
};

__host__ __device__ inline void profPlan(Profile &p, float start, float target)
{
    p.start = start; p.target = target;
    const float d = fabsf(target - start);
    p.valid = d > 1e-4f && isfinite(d);
    if (!p.valid) {
        p.T = p.Tj = p.Tacc = p.Tv = p.jerk = p.aPeak = p.vPeak = 0.0f;
        p.v1 = p.q1 = p.v2 = p.q2 = p.qAcc = 0.0f;
        return;
    }
    const float vmax = kVmax, amax = kAmax, jmax = kJmax;
    p.jerk = jmax;
    const float Ta = amax / jmax;
    const float vAtFullAccel = amax * Ta;
    const float TjCap = fminf(Ta, sqrtf(vmax / jmax));
    const float plateauCap = (vmax >= vAtFullAccel)
                           ? fmaxf(0.0f, vmax / amax - Ta) : 0.0f;
    const float TaccCap = 2.0f * TjCap + plateauCap;
    const float dCrit = vmax * TaccCap;
    float Tj, Tacc, Tv;
    if (d >= dCrit) {
        Tj = TjCap; Tacc = TaccCap; Tv = fmaxf(0.0f, d / vmax - Tacc);
    } else if (plateauCap > 0.0f) {
        Tj = Ta;
        Tacc = 0.5f * (Ta + sqrtf(Ta * Ta + 4.0f * d / amax));
        if (Tacc < 2.0f * Ta) {
            Tj = cbrtf(d / (2.0f * jmax));
            Tacc = 2.0f * Tj;
        }
        Tv = 0.0f;
    } else {
        Tj = cbrtf(d / (2.0f * jmax));
        Tacc = 2.0f * Tj;
        Tv = 0.0f;
    }
    Tj = fminf(Tj, Ta);
    Tacc = fmaxf(Tacc, 2.0f * Tj);
    p.Tj = Tj; p.Tacc = Tacc; p.Tv = Tv; p.T = 2.0f * Tacc + Tv;
    const float plateau = Tacc - 2.0f * Tj;
    p.aPeak = jmax * Tj;
    p.vPeak = p.aPeak * (Tacc - Tj);
    p.v1 = 0.5f * jmax * Tj * Tj;
    p.q1 = jmax * Tj * Tj * Tj / 6.0f;
    p.v2 = p.v1 + p.aPeak * plateau;
    p.q2 = p.q1 + p.v1 * plateau + 0.5f * p.aPeak * plateau * plateau;
    p.qAcc = 0.5f * p.vPeak * Tacc;
}

__host__ __device__ inline void profStretch(Profile &p, float durationMs)
{
    if (!p.valid || !(p.T > 0.0f) || !isfinite(durationMs)) return;
    const float k = durationMs / (p.T * 1000.0f);
    if (!(k > 1.0f + 1e-6f)) return;
    p.Tj *= k; p.Tacc *= k; p.Tv *= k;
    p.T = durationMs * 0.001f;
    p.jerk /= k * k * k;
    p.aPeak /= k * k;
    p.vPeak /= k;
    p.v1 /= k; p.v2 /= k;
}

__host__ __device__ inline void profFirstHalf(const Profile &p, float t,
                                              float &disp, float &vel, float &acc)
{
    if (t <= p.Tj) {
        acc = p.jerk * t; vel = 0.5f * p.jerk * t * t;
        disp = p.jerk * t * t * t / 6.0f;
    } else if (t <= p.Tacc - p.Tj) {
        const float tau = t - p.Tj;
        acc = p.aPeak; vel = p.v1 + p.aPeak * tau;
        disp = p.q1 + p.v1 * tau + 0.5f * p.aPeak * tau * tau;
    } else if (t <= p.Tacc) {
        const float x = t - (p.Tacc - p.Tj);
        acc = p.aPeak - p.jerk * x;
        vel = p.v2 + p.aPeak * x - 0.5f * p.jerk * x * x;
        disp = p.q2 + p.v2 * x + 0.5f * p.aPeak * x * x - p.jerk * x * x * x / 6.0f;
    } else {
        acc = 0.0f; vel = p.vPeak; disp = p.qAcc + p.vPeak * (t - p.Tacc);
    }
}

__host__ __device__ inline void profSample(const Profile &p, float t,
                                           float &pos, float &vel, float &acc)
{
    pos = p.start; vel = 0.0f; acc = 0.0f;
    if (!p.valid || !(t > 0.0f)) return;
    if (t + 1e-7f >= p.T) { pos = p.target; return; }
    const bool mirror = t > 0.5f * p.T;
    float disp, v, a;
    profFirstHalf(p, mirror ? (p.T - t) : t, disp, v, a);
    const float dir = (p.target > p.start) ? 1.0f : -1.0f;
    pos = mirror ? p.target - dir * disp : p.start + dir * disp;
    vel = dir * v;
    acc = mirror ? -dir * a : dir * a;
}

// ── Plant ───────────────────────────────────────────────────────────────────
struct Plant {
    float y, p, vy, vp, xr, vr, xrp, vrp;
    float slotY[8], slotP[8];
};
__host__ __device__ inline void plantReset(Plant &pl)
{
    pl.y = pl.p = pl.vy = pl.vp = pl.xr = pl.vr = pl.xrp = pl.vrp = 0.0f;
    for (int i = 0; i < 8; ++i) { pl.slotY[i] = pl.slotP[i] = 0.0f; }
}
__host__ __device__ inline void plantTick(Plant &pl, int tick,
                                          float cmdY, float cmdP,
                                          const PlantCfg &cfg)
{
    pl.slotY[tick & 7] = cmdY;
    pl.slotP[tick & 7] = cmdP;
    const int src = tick - cfg.delay;
    const float rawY = (src >= 0) ? pl.slotY[src & 7] : 0.0f;
    const float rawP = (src >= 0) ? pl.slotP[src & 7] : 0.0f;
    const float cy = clampf(rawY + cfg.biasY, -cfg.cmdLim, cfg.cmdLim);
    const float cp = clampf(rawP + cfg.biasP, -cfg.cmdLim, cfg.cmdLim);
    const float step = kDt / fmaxf(cfg.tau, 1e-6f);
    pl.vy += (cy - pl.vy) * step;
    pl.vp += (cp - pl.vp) * step;
    if (cfg.resonance) {
        const float wn = cfg.wn, z = cfg.zeta;
        pl.vr  += (wn * wn * (cy - pl.xr)  - 2.0f * z * wn * pl.vr)  * kDt;
        pl.xr  += pl.vr * kDt;
        pl.vrp += (wn * wn * (cp - pl.xrp) - 2.0f * z * wn * pl.vrp) * kDt;
        pl.xrp += pl.vrp * kDt;
    } else {
        pl.vr = pl.xr = pl.vrp = pl.xrp = 0.0f;
    }
    pl.y += (pl.vy + pl.xr) * kDt;
    pl.p += (pl.vp + pl.xrp) * kDt;
}
__host__ __device__ inline float plantMeasY(const Plant &pl, const PlantCfg &cfg)
{
    return cfg.quant * roundf(pl.y / cfg.quant);
}
__host__ __device__ inline float plantMeasP(const Plant &pl, const PlantCfg &cfg)
{
    return cfg.quant * roundf(pl.p / cfg.quant);
}

// ── Controller (2-DOF + common sigma + settle) ─────────────────────────────
struct Ctl {
    bool first;
    float errPrevX, errPrevZ;
    float slewX, slewZ;
    float ffX, ffZ;
    float dampX, dampZ;
    bool  sigmaInitX, sigmaInitZ;
    float sigmaX, sigmaZ;        // common-sigma filtered velocity estimate
    float estErrX, estErrZ;
    float dFiltX, dFiltZ;        // 2-DOF derivative filter
    float cmdFiltX, cmdFiltZ;    // settle-phase command smoother
    float prevFeedX, prevFeedZ;
};

__host__ __device__ inline void ctlReset(Ctl &c)
{
    c.first = true;
    c.errPrevX = c.errPrevZ = 0.0f;
    c.slewX = c.slewZ = 0.0f;
    c.ffX = c.ffZ = 0.0f;
    c.dampX = c.dampZ = 0.0f;
    c.sigmaInitX = c.sigmaInitZ = false;
    c.sigmaX = c.sigmaZ = 0.0f;
    c.estErrX = c.estErrZ = 0.0f;
    c.dFiltX = c.dFiltZ = 0.0f;
    c.cmdFiltX = c.cmdFiltZ = 0.0f;
    c.prevFeedX = c.prevFeedZ = 0.0f;
}

__host__ __device__ inline float ffWeight(float e, float soft, float full)
{
    const float u = clampf((fabsf(e) - soft) / fmaxf(0.01f, full - soft), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

// errX = measX - virtualX; settle latches the reduced gains / sigma command
// smoother; ccX/ccZ are the already-scaled Koren PI corrections (deg/s).
__host__ __device__ inline void ctlStep(Params p, Ctl &c,
                                        float errX, float errZ,
                                        float feedX, float feedZ,
                                        float ccX, float ccZ,
                                        bool settle,
                                        float &cmdX, float &cmdZ)
{
    const float alphaH = kDt / (kDt + fmaxf(p.tauH, 1e-3f));
    if (c.first) {
        c.errPrevX = errX; c.errPrevZ = errZ;
        c.ffX = feedX / kG0; c.ffZ = feedZ / kG0;
        c.prevFeedX = feedX; c.prevFeedZ = feedZ;
        c.cmdFiltX = 0.0f; c.cmdFiltZ = 0.0f;
        c.first = false;
    }
    if (c.prevFeedX != 0.0f && feedX == 0.0f) {
        c.slewX = 0.0f; c.errPrevX = errX; c.ffX = 0.0f;
    }
    if (c.prevFeedZ != 0.0f && feedZ == 0.0f) {
        c.slewZ = 0.0f; c.errPrevZ = errZ; c.ffZ = 0.0f;
    }
    c.prevFeedX = feedX; c.prevFeedZ = feedZ;

    // COMMON SIGMA observer: one tauH for both axes.
    const float rawVX = clampf((errX - c.estErrX) / kDt, -100.0f, 100.0f);
    const float rawVZ = clampf((errZ - c.estErrZ) / kDt, -100.0f, 100.0f);
    c.sigmaX = c.sigmaInitX ? (alphaH * rawVX + (1.0f - alphaH) * c.sigmaX) : rawVX;
    c.sigmaZ = c.sigmaInitZ ? (alphaH * rawVZ + (1.0f - alphaH) * c.sigmaZ) : rawVZ;
    c.sigmaInitX = c.sigmaInitZ = true;
    c.estErrX = errX; c.estErrZ = errZ;

    const float kp = p.kp * (settle ? p.settleKpMul : 1.0f);
    const float kdBase = p.kd * (settle ? p.settleKdMul : 1.0f);
    const float nx2 = clampf(fabsf(errX), 0.0f, 1.0f);
    const float nz2 = clampf(fabsf(errZ), 0.0f, 1.0f);
    const float kdX = kdBase + (1.0f - 0.5f * nx2) * 0.45f;
    const float kdZ = kdBase + (1.0f - 0.5f * nz2) * 0.45f;

    // 2-DOF: P full, D on the MEASUREMENT (common-sigma velocity), weight
    // beta.  Positive sign gives velocity feedback after the command's sign
    // inversion; the kDt factor keeps the autotune Kd (up to 5) in deg/s.
    const float dMeasX = kdX * c.sigmaX * kDt;
    const float dMeasZ = kdZ * c.sigmaZ * kDt;
    c.dFiltX += (kDt / (kTauD + kDt)) * (dMeasX - c.dFiltX);
    c.dFiltZ += (kDt / (kTauD + kDt)) * (dMeasZ - c.dFiltZ);
    const float dX = kBeta2Dof * c.dFiltX;
    const float dZ = kBeta2Dof * c.dFiltZ;

    const float rateX = (errX - c.errPrevX) / kDt + feedX;
    const float rateZ = (errZ - c.errPrevZ) / kDt + feedZ;
    float uX = kp * errX + dX + 0.75f * kDt * kp * rateX;
    float uZ = kp * errZ + dZ + 0.75f * kDt * kp * rateZ;
    c.errPrevX = errX; c.errPrevZ = errZ;

    const float nearX = clampf(1.0f - fabsf(errX), 0.0f, 1.0f);
    const float nearZ = clampf(1.0f - fabsf(errZ), 0.0f, 1.0f);
    c.dampX += (kDt / (kDt + kTLead * (1.5f + nearX))) * (rateX - c.dampX);
    c.dampZ += (kDt / (kDt + kTLead * (1.5f + nearZ))) * (rateZ - c.dampZ);
    const float extraZ = fmaxf(0.0f, kTdPitch - 0.75f * kDt);
    uZ += fabsf(kp) * extraZ * c.dampZ;

    uX += p.ff * c.sigmaX * kTLead * ffWeight(errX, 0.5f, 3.0f);
    uZ += p.ff * c.sigmaZ * kTLead * ffWeight(errZ, 1.0f, 4.0f);

    uX += ccX; uZ += ccZ;
    uX = clampf(uX, -kOutLim, kOutLim);
    uZ = clampf(uZ, -kOutLim, kOutLim);

    float slewX = c.slewX + clampf(uX - c.slewX, -kSlew * kDt, kSlew * kDt);
    float slewZ = c.slewZ + clampf(uZ - c.slewZ, -kSlew * kDt, kSlew * kDt);
    c.slewX = slewX; c.slewZ = slewZ;

    c.ffX += 0.35f * (feedX / kG0 - c.ffX);
    c.ffZ += 0.35f * (feedZ / kG0 - c.ffZ);
    slewX = clampf(slewX - c.ffX, -kOutLim, kOutLim);
    slewZ = clampf(slewZ - c.ffZ, -kOutLim, kOutLim);

    cmdX = -slewX;
    cmdZ = -slewZ;
    if (settle) {
        // Common-sigma smoother on the settled command (same tauH).
        c.cmdFiltX += alphaH * (cmdX - c.cmdFiltX);
        c.cmdFiltZ += alphaH * (cmdZ - c.cmdFiltZ);
        cmdX = c.cmdFiltX;
        cmdZ = c.cmdFiltZ;
    } else {
        c.cmdFiltX = cmdX; c.cmdFiltZ = cmdZ;
    }
}

// ── Per-move metrics ───────────────────────────────────────────────────────
struct MoveMetrics {
    float perpDev, perpBrakeMax, finalErr, over, tv, pathLen, endX, endZ;
    float driftX, driftZ;
    int   brakeTick, perpRise, dzFlipsMono, cmdFlipX, cmdFlipZ, errFlipX, errFlipZ;
};

__host__ __device__ inline void metricsReset(MoveMetrics &m)
{
    m.perpDev = m.perpBrakeMax = m.finalErr = m.over = m.tv = m.pathLen = 0.0f;
    m.endX = m.endZ = 0.0f;
    m.driftX = m.driftZ = 0.0f;
    m.brakeTick = -1;
    m.perpRise = m.dzFlipsMono = 0;
    m.cmdFlipX = m.cmdFlipZ = m.errFlipX = m.errFlipZ = 0;
}

__host__ __device__ inline MoveMetrics simulateMove(Params p, PlantCfg cfg,
                                                    float dx, float dz,
                                                    bool computePerp,
                                                    float chordEndX,
                                                    float chordEndZ,
                                                    int brakeTickIn)
{
    MoveMetrics m;
    metricsReset(m);

    Profile px, pz;
    profPlan(px, 0.0f, dx);
    profPlan(pz, 0.0f, dz);
    const float commonMs = fmaxf(px.T, pz.T) * 1000.0f;
    profStretch(px, commonMs);
    profStretch(pz, commonMs);

    Plant pl; plantReset(pl);
    Ctl ctl; ctlReset(ctl);

    const float Dx = dx, Dz = dz;
    const float dLen = sqrtf(Dx * Dx + Dz * Dz);
    const float nx = -Dz / dLen, nz = Dx / dLen;
    const float xDir = (dx >= 0.0f) ? 1.0f : -1.0f;
    const float zDir = (dz >= 0.0f) ? 1.0f : -1.0f;

    float measX = 0.0f, measZ = 0.0f;
    float prevX = 0.0f, prevZ = 0.0f;
    float prevCmdX = 0.0f, prevCmdZ = 0.0f;
    int lastDzMono = 0;
    int lastCmdX = 0, lastCmdZ = 0, lastErrX = 0, lastErrZ = 0;
    int holdTick = -1;
    bool braked = false;
    float ccInt = 0.0f;
    float prevDev = 0.0f;
    bool prevDevValid = false;
    // OLS accumulators for drift in the hold window
    double nH = 0.0, sxH = 0.0, syX = 0.0, syZ = 0.0, sxxH = 0.0, sxyX = 0.0, sxyZ = 0.0;

    for (int tick = 0; tick < kMaxTicks; ++tick) {
        const float t = tick * kDt;
        float vx, vz, vy, vp, axD, azD;
        profSample(px, t, vx, vy, axD);
        profSample(pz, t, vz, vp, azD);
        const bool done = (t + 1e-7f >= px.T);

        if (holdTick < 0 && done) {
            holdTick = tick;
            plantTick(pl, tick, 0.0f, 0.0f, cfg);
            measX = plantMeasY(pl, cfg);
            measZ = plantMeasP(pl, cfg);
            m.tv += fabsf(prevCmdX) + fabsf(prevCmdZ);
            prevCmdX = prevCmdZ = 0.0f;
            lastCmdX = lastCmdZ = 0;
            m.over = fmaxf(m.over, fmaxf(0.0f, xDir * (measX - dx)));
            m.over = fmaxf(m.over, fmaxf(0.0f, zDir * (measZ - dz)));
            // Hold OLS sample (this tick has t.ex/t.ez = target - actual).
            {
                const double xx = 0.0;
                nH += 1.0; sxH += xx; sxxH += xx * xx;
                syX += (double)(dx - measX); syZ += (double)(dz - measZ);
                sxyX += xx * (double)(dx - measX);
                sxyZ += xx * (double)(dz - measZ);
                const int sx = (int)signOfF(dx - measX, kErrFlipDb);
                const int sz = (int)signOfF(dz - measZ, kErrFlipDb);
                if (sx != 0) { if (lastErrX != 0 && sx != lastErrX) ++m.errFlipX; lastErrX = sx; }
                if (sz != 0) { if (lastErrZ != 0 && sz != lastErrZ) ++m.errFlipZ; lastErrZ = sz; }
            }
            if (computePerp) {
                const float qx = chordEndX, qz = chordEndZ;
                const float dev = fabsf(measX * qz - measZ * qx) / fmaxf(dLen, 1e-6f);
                m.perpDev = fmaxf(m.perpDev, dev);
                if (brakeTickIn < 0 || tick >= brakeTickIn) {
                    m.perpBrakeMax = fmaxf(m.perpBrakeMax, dev);
                    if (prevDevValid && dev > prevDev + 0.002f) ++m.perpRise;
                    prevDev = dev; prevDevValid = true;
                }
            }
            prevX = measX; prevZ = measZ;
            continue;
        }
        if (holdTick >= 0 && tick >= holdTick + kTailTicks) break;

        const bool hold = (holdTick >= 0);
        if (!braked && p.tauH > 0.0f) {
            const float vApproach = sqrtf(vy * vy + vp * vp);
            const float dBrake = vApproach * (kTauBrake + kDelayS) + p.brakeMargin;
            const float rx = dx - measX, rz = dz - measZ;
            if (sqrtf(rx * rx + rz * rz) <= dBrake) {
                braked = true;
                m.brakeTick = tick;
                ccInt = 0.0f;   // freeze/reset the CC integrator at brake
            }
        }
        const bool settle = braked || hold;

        float ccX = 0.0f, ccZ = 0.0f;
        if (!hold && !done && fabsf(Dx) > 0.5f && fabsf(Dz) > 0.5f) {
            const float e_c = (measX * Dz - measZ * Dx) / dLen;
            ccInt = clampf(ccInt + p.kCcKi * e_c * kDt, -5.0f, 5.0f);
            ccX = (p.C * e_c + ccInt) * nx;
            ccZ = (p.C * e_c + ccInt) * nz;
        }

        const float errXm = measX - vx;
        const float errZm = measZ - vz;
        const float fX = hold ? 0.0f : vy;
        const float fZ = hold ? 0.0f : vp;
        float cmdX, cmdZ;
        ctlStep(p, ctl, errXm, errZm, fX, fZ,
                hold ? 0.0f : ccX, hold ? 0.0f : ccZ, settle, cmdX, cmdZ);

        plantTick(pl, tick, cmdX, cmdZ, cfg);
        measX = plantMeasY(pl, cfg);
        measZ = plantMeasP(pl, cfg);
        m.endX = measX; m.endZ = measZ;

        const float dxs = measX - prevX, dzs = measZ - prevZ;
        m.pathLen += sqrtf(dxs * dxs + dzs * dzs);
        if (dxs * xDir > 0.001f) {
            const int sz = (int)signOfF(dzs, kDzDb);
            if (sz != 0) {
                if (lastDzMono != 0 && sz != lastDzMono) ++m.dzFlipsMono;
                lastDzMono = sz;
            }
        }
        m.over = fmaxf(m.over, fmaxf(0.0f, xDir * (measX - dx)));
        m.over = fmaxf(m.over, fmaxf(0.0f, zDir * (measZ - dz)));
        m.tv += fabsf(cmdX - prevCmdX) + fabsf(cmdZ - prevCmdZ);
        prevCmdX = cmdX; prevCmdZ = cmdZ;

        if (hold) {
            const double xx = (double)(tick - holdTick) * (double)kDt;
            nH += 1.0; sxH += xx; sxxH += xx * xx;
            syX += (double)(dx - measX); syZ += (double)(dz - measZ);
            sxyX += xx * (double)(dx - measX);
            sxyZ += xx * (double)(dz - measZ);
            const int cx = (int)signOfF(cmdX, kCmdFlipDb);
            const int cz = (int)signOfF(cmdZ, kCmdFlipDb);
            if (cx != 0) { if (lastCmdX != 0 && cx != lastCmdX) ++m.cmdFlipX; lastCmdX = cx; }
            if (cz != 0) { if (lastCmdZ != 0 && cz != lastCmdZ) ++m.cmdFlipZ; lastCmdZ = cz; }
            const int ex = (int)signOfF(dx - measX, kErrFlipDb);
            const int ez = (int)signOfF(dz - measZ, kErrFlipDb);
            if (ex != 0) { if (lastErrX != 0 && ex != lastErrX) ++m.errFlipX; lastErrX = ex; }
            if (ez != 0) { if (lastErrZ != 0 && ez != lastErrZ) ++m.errFlipZ; lastErrZ = ez; }
        }

        if (computePerp) {
            const float qx = chordEndX, qz = chordEndZ;
            const float dev = fabsf(measX * qz - measZ * qx) / fmaxf(dLen, 1e-6f);
            m.perpDev = fmaxf(m.perpDev, dev);
            if (brakeTickIn < 0 || tick >= brakeTickIn) {
                m.perpBrakeMax = fmaxf(m.perpBrakeMax, dev);
                if (prevDevValid && dev > prevDev + 0.002f) ++m.perpRise;
                prevDev = dev; prevDevValid = true;
            }
        }
        prevX = measX; prevZ = measZ;
    }

    m.finalErr = fmaxf(fabsf(dx - m.endX), fabsf(dz - m.endZ));
    if (nH > 1.0 && nH * sxxH - sxH * sxH > 1e-12) {
        const double den = nH * sxxH - sxH * sxH;
        // slope of (target - actual) -> negate for actual-angle drift
        m.driftX = fabsf((float)((nH * sxyX - sxH * syX) / den));
        m.driftZ = fabsf((float)((nH * sxyZ - sxH * syZ) / den));
    }
    return m;
}

struct SweepResult {
    float perpDev, perpBrakeMax, finalErr, over, tv, pathRatio;
    float drift;
    int   perpRise, dzFlips, cmdFlips, errFlips;
    float endX[3], endZ[3];
};

__host__ __device__ inline SweepResult evaluate(Params p, PlantCfg cfg)
{
    const float dx[3] = {+50.0f, -60.0f, +120.0f};
    const float dz[3] = {+20.0f, +30.0f, -40.0f};
    SweepResult r;
    r.perpDev = r.perpBrakeMax = r.finalErr = r.over = r.tv = r.pathRatio = 0.0f;
    r.drift = 0.0f;
    r.perpRise = r.dzFlips = r.cmdFlips = r.errFlips = 0;
    for (int i = 0; i < 3; ++i) {
        const MoveMetrics a = simulateMove(p, cfg, dx[i], dz[i], false, 0, 0, -1);
        const MoveMetrics b = simulateMove(p, cfg, dx[i], dz[i], true,
                                           a.endX, a.endZ, a.brakeTick);
        r.endX[i] = a.endX; r.endZ[i] = a.endZ;
        r.perpDev  = fmaxf(r.perpDev, b.perpDev);
        r.perpBrakeMax = fmaxf(r.perpBrakeMax, b.perpBrakeMax);
        r.finalErr = fmaxf(r.finalErr, b.finalErr);
        r.over     = fmaxf(r.over, b.over);
        r.tv       = fmaxf(r.tv, b.tv);
        r.drift    = fmaxf(r.drift, fmaxf(b.driftX, b.driftZ));
        r.dzFlips  = (r.dzFlips > b.dzFlipsMono) ? r.dzFlips : b.dzFlipsMono;
        r.cmdFlips = (r.cmdFlips > fmaxf(b.cmdFlipX, b.cmdFlipZ))
                   ? r.cmdFlips : (int)fmaxf(b.cmdFlipX, b.cmdFlipZ);
        r.errFlips = (r.errFlips > fmaxf(b.errFlipX, b.errFlipZ))
                   ? r.errFlips : (int)fmaxf(b.errFlipX, b.errFlipZ);
        r.perpRise += b.perpRise;
        const float chord = sqrtf(dx[i] * dx[i] + dz[i] * dz[i]);
        r.pathRatio += b.pathLen / fmaxf(chord, 1e-6f);
    }
    r.pathRatio /= 3.0f;
    return r;
}

// EXACTLY the 8 requested gates: 7 harness metrics + command TV.
__host__ __device__ inline int metricFails(const SweepResult &r)
{
    int f = 0;
    if (!(r.perpDev  <= kThPerp))    ++f;   // 1 perp
    if (!(r.dzFlips  <= kThDzFlip))  ++f;   // 2 dZflip@dXmono
    if (!(r.finalErr <= kThFinal))   ++f;   // 3 finalErr
    if (!(r.over     <= kThOverE2E)) ++f;   // 4 over (E2E; 5 deg large_move is looser)
    if (!(r.errFlips <= kThErrFlip)) ++f;   // 5 errFlips
    if (!(r.cmdFlips <= kThCmdFlip)) ++f;   // 6 cmdFlips
    if (!(r.drift    <= kThDrift))   ++f;   // 7 drift
    if (!(r.tv       <= kThTV))      ++f;   // 8 command TV
    return f;
}
// Model-only anti-cheat gates (not harness thresholds): no standstill / no
// growing perpendicular deviation.
__host__ __device__ inline int antiFails(const SweepResult &r)
{
    int f = 0;
    if (!(r.pathRatio >= kMinPathRatio)) ++f;
    if (!(r.perpRise <= kThPerpRise)) ++f;
    return f;
}
__host__ __device__ inline int hardFails(const SweepResult &r)
{
    return metricFails(r) + antiFails(r);
}

__host__ __device__ inline float scoreOf(const SweepResult &r)
{
    const int f = hardFails(r);
    float viol = 0.0f, soft = 0.0f;
    viol += 50.0f * fmaxf(0.0f, r.finalErr / kThFinal - 1.0f);   // mandatory gate
    viol += 20.0f * fmaxf(0.0f, r.perpDev / kThPerp - 1.0f);
    viol +=  5.0f * fmaxf(0.0f, (float)r.dzFlips - kThDzFlip);
    viol += 30.0f * fmaxf(0.0f, r.over / kThOverE2E - 1.0f);
    viol +=  5.0f * fmaxf(0.0f, (float)r.errFlips - kThErrFlip);
    viol +=  5.0f * fmaxf(0.0f, (float)r.cmdFlips - kThCmdFlip);
    viol += 20.0f * fmaxf(0.0f, r.drift / kThDrift - 1.0f);
    viol +=  0.5f * fmaxf(0.0f, r.tv / kThTV - 1.0f);
    viol += 10.0f * fmaxf(0.0f, (float)r.perpRise - kThPerpRise);
    viol += 20.0f * fmaxf(0.0f, kMinPathRatio - r.pathRatio);
    soft = (r.perpDev / kThPerp + (float)r.dzFlips / kThDzFlip +
            r.finalErr / kThFinal + 3.0f * r.over / kThOverE2E +
            (float)r.errFlips / kThErrFlip + (float)r.cmdFlips / kThCmdFlip +
            r.drift / kThDrift + r.tv / kThTV +
            1.5f * r.perpRise / kThPerpRise) / 11.5f;
    return 1000.0f * (float)f + viol + soft;
}

__host__ __device__ inline bool allHardOk(const SweepResult &r)
{
    return metricFails(r) == 0 && antiFails(r) == 0;
}

} // namespace gsweep
#endif // GOEN220_GPU_SWEEP_CORE_H
