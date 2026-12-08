// ─────────────────────────────────────────────────────────────────────────────
// Shared GSP plant fixture for synthetic HOST tests (header-only, C++17).
//
// No Qt, no production sources, no wall clock and no randomness: every
// sample()/tick() is a pure function of the tick sequence and of the commands
// that were actually applied.  Two layers are provided:
//
//   1. GspPlant       - continuous plant (delay, lag, resonance, drift,
//                       telemetry quantization, saturation).
//   2. vdb::* + UartGspEmulator - byte-level VDB UART emulator which accepts
//                       real-shaped CONTROL_SPEED frames and answers with
//                       STATUS frames (see GyroPlatformProtocol.h/VdbProtocol.h).
//
// PROVENANCE / AUTHORITY MAP — TWO real model sources are now in play:
//   [R26]  offline identify.py, board run 2026-10-05, raw journald [PATH]/[PLANT]
//          trace (Software/tests/platform_id/BOARD_RUN.md, n as recorded there).
//   [SVC]  in-service platform_identifier.cpp, platform_model.json captured on
//          the board 2026-10-05T11:20:21Z (snapshot in tests/unit/data/).
// Only fields with valid=true / measured=true are board measurements.  Nothing
// below is tuned to make a test PASS; no threshold lives in this file.  The
// numbers are deliberately UNCHANGED while the two sources are reconciled.
//
//   AUTHORITATIVE [R26] (valid=true), applied verbatim:
//     dtS             = 0.020 s          (R26 n=749; SVC n=732 -> same value)
//     angleQuantDeg   = 0.00067 deg      (R26 n=428, raw journald [PATH] actual,
//                                         6 significant digits). This is the
//                                         QUANTUM of the 6-digit TEXTUAL angle
//                                         representation (stable 0.000671..0.000680).
//   The in-service producer ALSO reports a `quantDeg` (0.000732 -> 0.001404 ->
//   0.001373 deg, alt cluster 0.003418), but that is a DIFFERENT observable:
//   the |delta angle| between consecutive 20 ms control ticks on the float32
//   STATUS ring during the P0-P3 excitation sweep (availability-jitter limited).
//   platform_identifier.cpp publishes it as `angleStatusIncrementDeg` — the
//   same rename precedent as statusGapInternalMs / statusReplyProxyMs — so it
//   is NEVER cross-compared with, nor substituted for, the R26 quantum.
//   Hence NO dual-measured conflict remains: kAngleQuantProv.conflict=false and
//   kAngleQuantDeg=0.00067 stays the single applied authority.
//   AUTHORITATIVE [R26] STATUS timings live in sim_core.js PLATFORMS.rk3588_mali:
//     statusPollMs=16 (n=4968, UART TX interval), statusReplyMs=16 (n=626),
//     statusReplyP95Ms=60, statusGapP95Ms=22, statusGapMaxMs=49.
//   The in-service marker ring measures DIFFERENT quantities; they are NOT
//   compared with (and never replace) the R26 TX/reply fields:
//     statusGapInternalMs=24 (n=255, spread=21) — gaps between internal markers;
//     statusReplyProxyMs=24   (n=140, spread=21) — first angle change after
//                              STATUS = reply + mechanical lag.
//
//   NO AUTHORITATIVE MEASUREMENT — FITTED ASSUMPTIONS, kept unchanged and
//   explicitly marked below and in gsp_board::*Prov (`source` names the owner):
//     delayTicks=5 / 100 ms, rateTauS=0.06 s, resonanceWn=25 rad/s (4 Hz),
//     resonanceZeta=0.30, biasYaw=+0.627131 / biasPitch=-0.307684 deg/s
//     (config.ini / relaxed diagnostic, not a valid Hold measurement),
//     cmdLimitDegS=30, crossCoupling=0, dir=+1.
//     SVC claims measured values for delay (100 ms, n=11), tau (225.6 ms, n=1),
//     res (12.5 Hz, n=4), zeta (0.0415, n=4), coupling (0.012, n=2) and dir
//     (+1, n=11).  These claims are DISCLOSED, not applied: tau n=1 and
//     coupling n=2 are below the n>=3 consistency floor, and R26 marks all of
//     them valid=false.  No number is replaced pending a joint decision.
//     Preliminary 130.9 rad/s / zeta=0.051 had n=2 and is NOT applied.
//     a_real has NO certified number: 50..90 deg/s^2 is an unstable estimate.
//     The `accelDegS2=200` used by sim_core.js theoreticalMin() therefore
//     conflicts with this plant's slewDegS=30 (about 30 deg/s^2 ramp); the
//     conflict is documented in sim_core.js `a_assumption` and is NOT resolved
//     by silently replacing either number.
//
//   Sign convention (fitted dir=+1): dir=+1 -> angle += cmd*dt (autotune /
//   motor-angle path, AFTER the algorithm's sign inversion); dir=-1 -> angle
//   -= cmd*dt (optical frame path).  The caller selects it per path.
// ─────────────────────────────────────────────────────────────────────────────
#ifndef GOEN220_TEST_GSP_PLANT_SIM_H
#define GOEN220_TEST_GSP_PLANT_SIM_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <limits>
#include <vector>

namespace goen220_test {

namespace gsp_board {

// Provenance/authority of each number below.  `source` states WHICH real
// source is authoritative for the value that is actually applied; a fitted
// field has no authoritative measurement.  `conflict` / `altValue` / `altMethod`
// exist only for genuinely DUAL-MEASURED fields (two sources both claiming
// measured=true for the SAME observable). They are all false/0/"" below: the
// in-service STATUS angle increment was renamed in the producer to
// angleStatusIncrementDeg, so it is no longer a second measurement of the R26
// encoder quantum and there is no disagreement to disclose.
struct Measurement {
    bool measured;      // valid/measured == true in the authoritative source
    bool fitted;        // host assumption, never presented as board data
    int  n;             // supporting sample count, 0 when not measured
    const char *source; // "R26 offline", "in-service", or fitted/no-authority
    bool conflict;      // true only for a genuine dual-measured disagreement
    double altValue;    // the *other* measured value when conflict == true (0 here)
    const char *altMethod; // method label of that other value ("" when absent)
};

constexpr Measurement kDtProv         = {true,  false, 749,
    "authority=R26 offline identify.py (dtS valid=true, n=749; SVC n=732 agrees)", false, 0.0, ""};
constexpr Measurement kAngleQuantProv = {true,  false, 428,
    "authority=R26 offline identify.py (applied 0.00067, n=428, raw journald [PATH] actual, 6 significant digits, textual angle quantum); in-service STATUS angle increment is a DIFFERENT observable (angleStatusIncrementDeg), NOT a second measurement and NOT compared",
    false, 0.0, ""};
constexpr Measurement kDelayProv      = {false, true, 0,
    "fitted (R26 valid=false; in-service claims 100 ms n=11, NOT applied)", false, 0.0, ""};
constexpr Measurement kTauProv        = {false, true, 0,
    "fitted (R26 valid=false; in-service claim n=1 below n>=3 floor, NOT applied)", false, 0.0, ""};
constexpr Measurement kResonanceProv  = {false, true, 0,
    "fitted (R26 valid=false; in-service claims 12.5 Hz n=4, NOT applied)", false, 0.0, ""};
constexpr Measurement kBiasProv       = {false, true, 0,
    "fitted (both R26 and in-service mark bias valid=false)", false, 0.0, ""};
constexpr Measurement kCmdLimitProv   = {false, true, 0,
    "fitted (both sources mark cmdLimitDegS valid=false)", false, 0.0, ""};
constexpr Measurement kCouplingProv   = {false, true, 0,
    "fitted (R26 valid=false; in-service claim n=2 below n>=3 floor, NOT applied)", false, 0.0, ""};
constexpr Measurement kDirProv        = {false, true, 0,
    "fitted (R26 valid=false; in-service claims +1 n=11, NOT applied)", false, 0.0, ""};

constexpr double kControlDtS        = 0.020;    // MEASURED [R26]: 20 ms (dtS n=749; SVC n=732 agrees)
constexpr int    kCommandDelayTicks = 5;        // FITTED, NOT MEASURED: delayTicks valid=false, n=0
constexpr double kCommandDelayS     = 0.100;    // FITTED, NOT MEASURED: 5 ticks x 20 ms
constexpr double kResonanceHz       = 4.0;      // FITTED, NOT MEASURED: resonanceWn valid=false, n=0
constexpr double kResonanceWn       = 25.0;     // FITTED, NOT MEASURED: rad/s ~= 4 Hz
constexpr double kResonanceZeta     = 0.30;     // FITTED, NOT MEASURED: resonanceZeta valid=false, n=0
constexpr double kRateTauS          = 0.06;     // FITTED, NOT MEASURED: rateTauS valid=false, n=0
constexpr double kBiasYawDegS       = +0.627131;// FITTED, NOT MEASURED: config.ini / relaxed diagnostic (valid=false)
constexpr double kBiasPitchDegS     = -0.307684;// FITTED, NOT MEASURED: diagnostic only (valid=false)
constexpr double kAngleQuantDeg     = 0.00067;  // AUTHORITY [R26] n=428 (raw [PATH] actual, 6 sig digits)
// NO second in-service estimate of this quantum is kept here: the producer's
// `quantDeg` is a STATUS-frame |delta angle| (angleStatusIncrementDeg), a
// different observable that must never be averaged with or substituted for
// the R26 value (no stale 0.001404 / 0.001373 constant lives in this header).
// In-service marker-ring metrics are DIFFERENT quantities from the R26 TX
// interval/reply latency.  They are disclosed here, never compared as if they
// were the same field (see sim_core.js MODEL_PROVENANCE).
constexpr double kStatusGapInternalMs = 24.0;   // MEASURED [SVC] n=255: internal STATUS marker gaps, spread=21 ms
constexpr double kStatusReplyProxyMs  = 24.0;   // MEASURED [SVC] n=140: first angle change after STATUS (reply + mechanical lag)
constexpr double kCmdLimitDegS      = 30.0;     // FITTED, NOT MEASURED: no safe saturation excited
constexpr double kCrossCoupling     = 0.0;      // FITTED, NOT MEASURED: no single-axis experiments
constexpr double kDir               = +1.0;     // FITTED, NOT MEASURED: no response-sign samples

} // namespace gsp_board

struct GspPlantConfig {
    // Independent realism switches.  An IDEAL control case switches all four
    // off (see setIdeal()) and must show zero command sign flips.
    enum Feature { Bias = 0, Quantization, Resonance, Delay, FeatureCount };

    double dtS            = gsp_board::kControlDtS;        // MEASURED
    int    delayTicks     = gsp_board::kCommandDelayTicks; // FITTED, NOT MEASURED
    double resonanceWn    = gsp_board::kResonanceWn;       // FITTED, NOT MEASURED
    double resonanceZeta  = gsp_board::kResonanceZeta;     // FITTED, NOT MEASURED
    double rateTauS       = gsp_board::kRateTauS;          // FITTED, NOT MEASURED
    double biasYawDegS    = gsp_board::kBiasYawDegS;       // FITTED, NOT MEASURED
    double biasPitchDegS  = gsp_board::kBiasPitchDegS;     // FITTED, NOT MEASURED
    double angleQuantDeg  = gsp_board::kAngleQuantDeg;     // MEASURED
    double cmdLimitDegS   = gsp_board::kCmdLimitDegS;      // FITTED, NOT MEASURED
    double crossCoupling  = gsp_board::kCrossCoupling;     // FITTED, NOT MEASURED
    double dir            = gsp_board::kDir;               // FITTED, NOT MEASURED

    bool enabled[FeatureCount] = {true, true, true, true};

    static GspPlantConfig defaults() { return GspPlantConfig{}; }

    void setEnabled(Feature f, bool on) { enabled[f] = on; }
    bool isEnabled(Feature f) const { return enabled[f]; }

    void setBiasEnabled(bool on)        { setEnabled(Bias, on); }
    void setQuantizationEnabled(bool on){ setEnabled(Quantization, on); }
    void setResonanceEnabled(bool on)   { setEnabled(Resonance, on); }
    void setDelayEnabled(bool on)       { setEnabled(Delay, on); }

    // onTrackerSpeed() adds the drift-bias compensation BEFORE the command is
    // serialized into a CONTROL_SPEED frame.  UART-level tests use these two
    // helpers so the wire carries exactly what the board sends.
    float hostYaw(float cmd) const
    {
        return float(cmd + (enabled[Bias] ? biasYawDegS : 0.0));
    }
    float hostPitch(float cmd) const
    {
        return float(cmd + (enabled[Bias] ? biasPitchDegS : 0.0));
    }

    // Convenience for the labelled IDEAL regression: no bias, no quantization,
    // no resonance and no command delay - only the 0.06 s rate lag remains.
    void setIdeal()
    {
        for (bool &flag : enabled) flag = false;
        crossCoupling = 0.0;
    }
};

// ── Calibrated plant ───────────────────────────────────────────────────────
// Deterministic: apply() advances exactly one control tick; the feedback is a
// pure function of the queued commands and the internal state.  No time(), no
// rand(), no Qt event loop.
class GspPlant {
public:
    explicit GspPlant(const GspPlantConfig &cfg = GspPlantConfig::defaults())
        : m_cfg(cfg)
    {}

    const GspPlantConfig &config() const { return m_cfg; }

    void reset()
    {
        m_yaw = m_pitch = 0.0f;
        m_vy = m_vp = 0.0f;
        m_xr = m_vr = m_xrp = m_vrp = 0.0f;
        m_histY.clear();
        m_histP.clear();
        m_tick = 0;
    }

    // Command plus the drift-bias compensation applied at the speed sink, then
    // saturated to the hardware limit.  Tests use it for "what really reached
    // the platform" metrics (the same value onTrackerSpeed() sends on wire).
    float appliedYaw(float cmd) const
    {
        const float v = cmd + (m_cfg.isEnabled(GspPlantConfig::Bias) ?
                                   float(m_cfg.biasYawDegS) : 0.0f);
        return clampCmd(v);
    }
    float appliedPitch(float cmd) const
    {
        const float v = cmd + (m_cfg.isEnabled(GspPlantConfig::Bias) ?
                                   float(m_cfg.biasPitchDegS) : 0.0f);
        return clampCmd(v);
    }

    // Advance ONE control tick.  A command submitted now is decoded
    // delayTicks ticks later when the delay feature is enabled.
    void apply(float cmdYaw, float cmdPitch, double dtS)
    {
        ++m_tick;
        const float y = appliedYaw(cmdYaw);
        const float p = appliedPitch(cmdPitch);
        m_histY.push_back(y);
        m_histP.push_back(p);

        const int last = static_cast<int>(m_histY.size()) - 1;
        int d = last;
        if (m_cfg.isEnabled(GspPlantConfig::Delay) && m_cfg.delayTicks > 0)
            d = std::max(0, last - m_cfg.delayTicks);
        const float cy = m_histY[static_cast<std::size_t>(d)];
        const float cp = m_histP[static_cast<std::size_t>(d)];
        const float crossY = crossX(cy, cp);
        const float crossP = crossX(cp, cy);

        // First-order platform rate lag: the drive rate cannot change
        // instantaneously, which is what lets the loop build up phase.
        const float step = float(dtS / std::max(m_cfg.rateTauS, 1e-6));
        m_vy += (crossY - m_vy) * step;
        m_vp += (crossP - m_vp) * step;

        // Lightly damped 4 Hz mechanical mode (semi-implicit Euler).
        float ry = 0.0f, rp = 0.0f;
        if (m_cfg.isEnabled(GspPlantConfig::Resonance)) {
            const float wn = float(m_cfg.resonanceWn);
            const float z  = float(m_cfg.resonanceZeta);
            m_vr  += (wn * wn * (crossY - m_xr)  - 2.0f * z * wn * m_vr)  * float(dtS);
            m_xr  += m_vr * float(dtS);
            m_vrp += (wn * wn * (crossP - m_xrp) - 2.0f * z * wn * m_vrp) * float(dtS);
            m_xrp += m_vrp * float(dtS);
            ry = m_xr; rp = m_xrp;
        }
        m_yaw   += (m_vy + ry) * float(dtS);
        m_pitch += (m_vp + rp) * float(dtS);
    }

    // ── telemetry: the algorithm only ever sees the quantized angle ───────
    float measuredAngleYaw() const
    {
        return quantize(m_yaw);
    }
    float measuredAnglePitch() const
    {
        return quantize(m_pitch);
    }
    float angleYaw() const { return m_yaw; }        // unquantized, diagnostics
    float anglePitch() const { return m_pitch; }
    float speedYaw() const { return m_vy + (m_cfg.isEnabled(GspPlantConfig::Resonance) ? m_xr : 0.0f); }
    float speedPitch() const { return m_vp + (m_cfg.isEnabled(GspPlantConfig::Resonance) ? m_xrp : 0.0f); }
    int tickCount() const { return m_tick; }

private:
    float clampCmd(float v) const
    {
        const float lim = float(m_cfg.cmdLimitDegS);
        return std::max(-lim, std::min(lim, v));
    }
    float crossX(float a, float b) const
    {
        // dir = +1: motor-angle/autotune path (angle += cmd*dt after the
        // algorithm's sign inversion); dir = -1: optical frame path.
        return float(m_cfg.dir) * (a + float(m_cfg.crossCoupling) * b);
    }
    float quantize(float a) const
    {
        if (!m_cfg.isEnabled(GspPlantConfig::Quantization))
            return a;
        const float q = float(m_cfg.angleQuantDeg);
        return q * std::round(a / q);
    }

    GspPlantConfig m_cfg;
    float m_yaw = 0.0f, m_pitch = 0.0f;
    float m_vy = 0.0f, m_vp = 0.0f;
    float m_xr = 0.0f, m_vr = 0.0f, m_xrp = 0.0f, m_vrp = 0.0f;
    std::vector<float> m_histY, m_histP;
    int m_tick = 0;
};

// ─────────────────────────────────────────────────────────────────────────────
// Byte-level VDB UART wire format.  Layout (from GyroPlatformProtocol.h /
// VdbProtocol.h, confirmed on board):
//
//   byte 0      : 0xAA start delimiter (INCLUDED in the CRC - the onboard
//                  CommandFactory::validateMessage() prepends it before
//                  goen220__crc8_calc(); CRC of `aa 00 ... be` == 0xd3)
//   byte 1      : VdbHeader.cmd        (0x00 WriteRequest for CONTROL_SPEED)
//   byte 2      : VdbHeader.status     (0x00)
//   bytes 3, 4  : VdbHeader.src.func / src.dev   (0, 0)
//   byte 5      : VdbHeader.dst.func   (0x03 CONTROL_SPEED / 0x05 STATUS)
//                 ^^^^ decodeFunctionId() reads THIS byte, not byte 4 (byte 4
//                 is src.device - reading it made commands appear "lost").
//   byte 6      : VdbHeader.dst.dev    (1, the platform)
//   bytes 7, 8  : VdbHeader.byteCount, little endian (8 for CONTROL_SPEED)
//   bytes 9..   : payload - two float32 LE (yaw, pitch) for CONTROL_SPEED
//   last byte   : CRC8 (poly 0x31, init 0xFF, xor 0x00, non-reflected)
//
// A real STATUS reply carries a much larger TelemetryUART structure; the
// emulator deliberately emits only the relevant float32 fields (angle and
// speed for both axes) so the test can stay header-only and independent of
// production sources.  STATUS is a response, so its function id lives in
// src.func (byte 3) while dst.func (byte 5) is 0.
// ─────────────────────────────────────────────────────────────────────────────
namespace vdb {

constexpr std::uint8_t kDelimiter       = 0xAA;
constexpr std::uint8_t kWriteRequest    = 0x00;
constexpr std::uint8_t kWriteResponse   = 0x80;
constexpr std::uint8_t kFuncHost        = 0x00;
constexpr std::uint8_t kFuncControlSpeed= 0x03;
constexpr std::uint8_t kFuncStatus      = 0x05;
constexpr std::uint8_t kDevPlatform     = 0x01;
constexpr std::size_t  kHeaderSize      = 8;    // bytes 1..8, after delimiter
constexpr std::size_t  kSpeedPayload    = 8;    // 2 x float32
constexpr std::size_t  kStatusPayload   = 16;   // 4 x float32 (test subset)
constexpr std::size_t  kSpeedFrameSize  = 1 + kHeaderSize + kSpeedPayload + 1;
constexpr std::size_t  kStatusFrameSize = 1 + kHeaderSize + kStatusPayload + 1;

using Bytes = std::vector<std::uint8_t>;

// Bitwise equivalent of Goen220Crc.cpp (table poly 0x31, init 0xFF, xor 0x00).
inline std::uint8_t crc8(const std::uint8_t *data, std::size_t size)
{
    std::uint8_t crc = 0xFF;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 0x80) ? std::uint8_t((crc << 1) ^ 0x31)
                               : std::uint8_t(crc << 1);
    }
    return crc;
}
inline std::uint8_t crc8(const Bytes &frame)
{
    return crc8(frame.data(), frame.size());
}

inline void appendFloatLE(Bytes &out, float v)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFF));
}

inline bool readFloatLE(const Bytes &b, std::size_t off, float &out)
{
    if (off + 4 > b.size()) return false;
    std::uint32_t bits = 0;
    for (int i = 0; i < 4; ++i)
        bits |= std::uint32_t(b[off + std::size_t(i)]) << (8 * i);
    std::memcpy(&out, &bits, sizeof(out));
    return std::isfinite(out);
}

inline Bytes makeControlSpeedFrame(float yaw, float pitch)
{
    Bytes f;
    f.reserve(kSpeedFrameSize);
    f.push_back(kDelimiter);                 // 0: AA
    f.push_back(kWriteRequest);              // 1: cmd
    f.push_back(0x00);                       // 2: status
    f.push_back(kFuncHost);                  // 3: src.func
    f.push_back(0x00);                       // 4: src.dev (NOT the function!)
    f.push_back(kFuncControlSpeed);          // 5: dst.func = 0x03
    f.push_back(kDevPlatform);               // 6: dst.dev = 1
    const std::uint16_t n = std::uint16_t(kSpeedPayload);
    f.push_back(std::uint8_t(n & 0xFF));     // 7: byteCount LE
    f.push_back(std::uint8_t(n >> 8));       // 8
    appendFloatLE(f, yaw);                   // 9..12
    appendFloatLE(f, pitch);                 // 13..16
    f.push_back(crc8(f.data(), f.size()));   // 17
    return f;
}

// Returns dst.function (byte 5), or -1 for a truncated frame.  For a STATUS
// *response* the function is src.function (byte 3); decodeStatus() handles it.
inline int decodeFunctionId(const Bytes &frame)
{
    if (frame.size() <= 5) return -1;
    return static_cast<int>(frame[5]);
}

inline bool decodeControlSpeed(const Bytes &frame, float &yaw, float &pitch)
{
    if (frame.size() != kSpeedFrameSize) return false;
    if (frame[0] != kDelimiter || frame[1] != kWriteRequest) return false;
    if (decodeFunctionId(frame) != int(kFuncControlSpeed)) return false;
    const std::size_t n = std::size_t(frame[7]) | (std::size_t(frame[8]) << 8);
    if (n != kSpeedPayload) return false;
    if (crc8(frame.data(), frame.size() - 1) != frame.back()) return false;
    return readFloatLE(frame, 9, yaw) && readFloatLE(frame, 13, pitch);
}

// STATUS response: src.func (byte 3) = 0x05, 4 float32 LE payload fields.
// The real GSP status is larger; only these fields are modelled here.
inline Bytes makeStatusFrame(float yawAngle, float pitchAngle,
                             float speedYaw, float speedPitch)
{
    Bytes f;
    f.reserve(kStatusFrameSize);
    f.push_back(kDelimiter);                 // 0: AA
    f.push_back(kWriteResponse);             // 1: cmd = 0x80 response
    f.push_back(0x00);                       // 2: status
    f.push_back(kFuncStatus);                // 3: src.func = 0x05 STATUS
    f.push_back(kDevPlatform);               // 4: src.dev = 1
    f.push_back(kFuncHost);                  // 5: dst.func = 0 (host)
    f.push_back(0x00);                       // 6: dst.dev
    const std::uint16_t n = std::uint16_t(kStatusPayload);
    f.push_back(std::uint8_t(n & 0xFF));     // 7: byteCount LE = 16
    f.push_back(std::uint8_t(n >> 8));       // 8
    appendFloatLE(f, yawAngle);              // 9..12
    appendFloatLE(f, pitchAngle);            // 13..16
    appendFloatLE(f, speedYaw);              // 17..20
    appendFloatLE(f, speedPitch);            // 21..24
    f.push_back(crc8(f.data(), f.size()));   // 25
    return f;
}

inline bool decodeStatus(const Bytes &frame, float &yawAngle, float &pitchAngle,
                         float &speedYaw, float &speedPitch)
{
    if (frame.size() != kStatusFrameSize) return false;
    if (frame[0] != kDelimiter || frame[3] != kFuncStatus) return false;
    const std::size_t n = std::size_t(frame[7]) | (std::size_t(frame[8]) << 8);
    if (n != kStatusPayload) return false;
    if (crc8(frame.data(), frame.size() - 1) != frame.back()) return false;
    return readFloatLE(frame, 9, yawAngle) &&
           readFloatLE(frame, 13, pitchAngle) &&
           readFloatLE(frame, 17, speedYaw) &&
           readFloatLE(frame, 21, speedPitch);
}

} // namespace vdb

// ── UART-level GSP emulator ────────────────────────────────────────────────
// Owns a FIFO of incoming CONTROL_SPEED frames, a deque of outgoing STATUS
// frames, the calibrated GspPlant and a monotonically increasing tick counter.
// All timing is expressed in ticks (1 tick = config.dtS, default 20 ms).
class UartGspEmulator {
public:
    explicit UartGspEmulator(const GspPlantConfig &cfg = GspPlantConfig::defaults())
        : m_plant(withDelayInFifo(cfg)), m_cfg(cfg)
    {}

    // Accepts only a structurally valid, CRC-correct CONTROL_SPEED frame.
    // A rejected frame is silently dropped (the real GSP does the same) and
    // false is returned so the test can count wire errors.
    bool pushRx(const vdb::Bytes &frame)
    {
        float yaw = 0.0f, pitch = 0.0f;
        if (!vdb::decodeControlSpeed(frame, yaw, pitch)) return false;
        // tick() increments m_tick before consuming, so +1 keeps the command
        // latency at exactly delayTicks controller steps (fitted 5 x 20 ms =
        // 100 ms; delayTicks valid=false in model_round2.json).
        const int due = m_tick + 1 + (m_cfg.isEnabled(GspPlantConfig::Delay)
                                          ? m_cfg.delayTicks : 0);
        m_rx.push_back(Pending{yaw, pitch, due});
        return true;
    }

    // Advance exactly ONE control tick.  A queued command is consumed only
    // when its fitted 100 ms (5-tick) delay has elapsed (NOT measured on the
    // board); then one STATUS frame with the quantized angle and the actual
    // drive speed is emitted.
    void tick()
    {
        ++m_tick;
        float yaw = 0.0f, pitch = 0.0f;
        if (!m_rx.empty() && m_rx.front().dueTick <= m_tick) {
            const Pending p = m_rx.front();
            m_rx.pop_front();
            yaw = p.yaw;
            pitch = p.pitch;
        }
        // No due command (startup, or tracking gate closed): the platform
        // coasts with a zero speed command for this tick.
        m_plant.apply(yaw, pitch, m_cfg.dtS);
        m_tx.push_back(vdb::makeStatusFrame(m_plant.measuredAngleYaw(),
                                            m_plant.measuredAnglePitch(),
                                            m_plant.speedYaw(),
                                            m_plant.speedPitch()));
    }

    bool hasTx() const { return !m_tx.empty(); }
    std::size_t pendingTx() const { return m_tx.size(); }
    std::size_t pendingRx() const { return m_rx.size(); }
    vdb::Bytes popTx()
    {
        if (m_tx.empty()) return {};
        const vdb::Bytes f = m_tx.front();
        m_tx.pop_front();
        return f;
    }
    void clearTx() { m_tx.clear(); }

    const GspPlant &plant() const { return m_plant; }
    const GspPlantConfig &config() const { return m_cfg; }
    int tickCount() const { return m_tick; }

private:
    // The FIFO below already implements the fitted 100 ms command delay, so
    // the inner continuous plant must NOT delay a second time.
    static GspPlantConfig withDelayInFifo(GspPlantConfig cfg)
    {
        cfg.setDelayEnabled(false);
        return cfg;
    }

    struct Pending { float yaw, pitch; int dueTick; };
    std::deque<Pending> m_rx;
    std::deque<vdb::Bytes> m_tx;
    GspPlant m_plant;
    GspPlantConfig m_cfg;
    int m_tick = 0;
};

} // namespace goen220_test

#endif // GOEN220_TEST_GSP_PLANT_SIM_H
