// ─────────────────────────────────────────────────────────────────────────────
// Deterministic consistency test: the GSP plant model must agree with the
// VALID board measurements, and every unmeasured field must be explicitly
// marked as fitted (never presented as a board value).
//
// Sources:
//   * gsp_plant_sim.h          - C++ plant constants + gsp_board::*Prov flags
//   * visualization/sim_core.js - DEFAULTS / PLATFORMS / MODEL_PROVENANCE
//   * model_round2.json (board run 2026-10-05) - embedded excerpt below
//
// This test checks ONLY provenance/consistency. It deliberately does NOT
// check any settling-time threshold (R22 stays open) and does NOT change any
// verdict or threshold. No wall clock, no randomness, no board access.
// ─────────────────────────────────────────────────────────────────────────────
#include "gsp_plant_sim.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what)
{
    if (ok) {
        std::cout << "PASS " << what << "\n";
    } else {
        std::cout << "FAIL " << what << "\n";
        ++g_failures;
    }
}

bool near(double a, double b)
{
    return std::fabs(a - b) <= 1e-9 * (1.0 + std::fabs(a) + std::fabs(b));
}

// Verbatim excerpt of Software/tests/platform_id/model_round2.json: the
// value/valid/n triples that the two model files must agree with.
// `value:null` + `valid:false` means NOT MEASURED in the board run.
const char *kRound2Excerpt = R"json({
  "dtS":{"value":0.02,"valid":true,"n":749},
  "delayTicks":{"value":null,"valid":false,"n":0},
  "rateTauS":{"value":null,"valid":false,"n":0},
  "resonanceWn":{"value":null,"valid":false,"n":0},
  "resonanceZeta":{"value":null,"valid":false,"n":0},
  "biasYawDegS":{"value":null,"valid":false,"n":0},
  "biasPitchDegS":{"value":null,"valid":false,"n":0},
  "angleQuantDeg":{"value":0.00067,"valid":true,"n":428},
  "cmdLimitDegS":{"value":null,"valid":false,"n":0},
  "crossCoupling":{"value":null,"valid":false,"n":0},
  "dir":{"value":null,"valid":false,"n":0},
  "statusPollMs":{"value":16.0,"valid":true,"n":4968},
  "statusReplyMs":{"value":16.0,"valid":true,"n":626},
  "statusReplyP95Ms":{"value":60.0,"valid":true,"n":626},
  "statusGapP95Ms":{"value":22.0,"valid":true,"n":4968},
  "statusGapMaxMs":{"value":49.0,"valid":true,"n":4968},
  "statusReplyCount":{"value":626,"valid":true,"n":626},
  "metricCmdFlip":{"value":1,"valid":true,"n":5},
  "metricTvDegS":{"value":5.1,"valid":true,"n":5}
})json";

struct Field {
    double value;
    bool hasValue;
    bool valid;
    int n;

    Field() : value(0.0), hasValue(false), valid(false), n(-1) {}
};

std::string skipWs(const std::string &s, std::size_t pos)
{
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' ||
                              s[pos] == '\n' || s[pos] == '\r')) {
        ++pos;
    }
    return pos < s.size() ? s.substr(pos) : std::string();
}

std::size_t skipWsPos(const std::string &s, std::size_t p)
{
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' ||
                            s[p] == '\n' || s[p] == '\r')) {
        ++p;
    }
    return p;
}

// The key must be a JSON KEY ("key": {), not a string *value* such as
// "field":"dtS" — otherwise the first following object belongs to another
// field and the comparison silently reads the wrong value.
std::string fieldObject(const std::string &json, const std::string &key)
{
    const std::string needle = "\"" + key + "\"";
    std::size_t p = json.find(needle);
    while (p != std::string::npos) {
        std::size_t colon = skipWsPos(json, p + needle.size());
        if (colon < json.size() && json[colon] == ':') {
            const std::size_t open = skipWsPos(json, colon + 1);
            if (open < json.size() && json[open] == '{') {
                int depth = 0;
                bool inString = false, escaped = false;
                for (std::size_t i = open; i < json.size(); ++i) {
                    const char ch = json[i];
                    if (inString) {
                        if (escaped) { escaped = false; }
                        else if (ch == '\\') { escaped = true; }
                        else if (ch == '"') { inString = false; }
                        continue;
                    }
                    if (ch == '"') { inString = true; continue; }
                    if (ch == '{') { ++depth; }
                    else if (ch == '}') {
                        if (--depth == 0) { return json.substr(open, i - open + 1); }
                    }
                }
            }
        }
        p = json.find(needle, p + 1);
    }
    return std::string();
}

bool parseField(const std::string &json, const std::string &key, Field &out)
{
    const std::string obj = fieldObject(json, key);
    if (obj.empty()) { return false; }

    const std::size_t vp = obj.find("\"value\"");
    if (vp == std::string::npos) { return false; }
    const std::string rest = skipWs(obj, obj.find(':', vp) + 1);
    if (rest.compare(0, 4, "null") == 0) {
        out.hasValue = false;
    } else {
        char *end = nullptr;
        out.value = std::strtod(rest.c_str(), &end);
        if (end == rest.c_str()) { return false; }
        out.hasValue = true;
    }
    out.valid = obj.find("\"valid\":true") != std::string::npos;
    const std::size_t np = obj.find("\"n\"");
    if (np != std::string::npos) {
        out.n = static_cast<int>(std::strtol(skipWs(obj, obj.find(':', np) + 1).c_str(),
                                             nullptr, 10));
    }
    return true;
}

// The v3 in-service dump carries legacy keys for two marker-based metrics:
// statusPollMs there is a gap between INTERNAL STATUS markers, not the R26
// UART TX interval; statusReplyMs is the first angle change after STATUS,
// i.e. reply + mechanical lag, not a clean reply. Give them their own names
// BEFORE comparing sources — only identical semantic names can conflict.
std::string semanticName(const std::string &source, const std::string &raw)
{
    if (source == "svc") {
        if (raw == "statusPollMs" || raw == "statusGapInternalMs")
            return "statusGapInternalMs";
        if (raw == "statusReplyMs" || raw == "statusReplyProxyMs")
            return "statusReplyProxyMs";
        if (raw == "dtMs") return "dtS"; // v3 alias; units normalised below
        if (raw == "quantDeg") return "angleStatusIncrementDeg"; // renamed in producer: NOT the R26 encoder quantum
    }
    return raw;
}

// A measured claim from ONE of the two real model sources.  `measured` is
// taken from the explicit `measured` key when present (both snapshots have
// it), otherwise from `valid` (the offline R26 rule: valid==true <=> measured).
struct Claim {
    bool found = false;
    bool measured = false;
    bool hasValue = false;
    double value = 0.0;
    int n = -1;
    std::string source;
    std::string unit;
};

Claim parseClaim(const std::string &json, const std::string &key)
{
    Claim c;
    const std::string obj = fieldObject(json, key);
    if (obj.empty()) { return c; }
    c.found = true;
    const std::size_t vp = obj.find("\"value\"");
    if (vp != std::string::npos) {
        const std::string rest = skipWs(obj, obj.find(':', vp) + 1);
        if (rest.compare(0, 4, "null") != 0) {
            char *end = nullptr;
            const double v = std::strtod(rest.c_str(), &end);
            if (end != rest.c_str()) { c.value = v; c.hasValue = true; }
        }
    }
    const std::size_t mp = obj.find("\"measured\"");
    c.measured = mp != std::string::npos
        ? obj.find("\"measured\":true", mp) != std::string::npos
        : obj.find("\"valid\":true") != std::string::npos;
    const std::size_t np = obj.find("\"n\"");
    if (np != std::string::npos) {
        c.n = static_cast<int>(std::strtol(skipWs(obj, obj.find(':', np) + 1).c_str(),
                                           nullptr, 10));
    }
    const std::size_t sp = obj.find("\"source\"");
    if (sp != std::string::npos) {
        const std::string rest = skipWs(obj, obj.find(':', sp) + 1);
        if (rest.compare(0, 1, "\"") == 0) {
            const std::size_t end = rest.find('"', 1);
            if (end != std::string::npos) { c.source = rest.substr(1, end - 1); }
        }
    }
    const std::size_t up = obj.find("\"unit\"");
    if (up != std::string::npos) {
        const std::string rest = skipWs(obj, obj.find(':', up) + 1);
        if (rest.compare(0, 1, "\"") == 0) {
            const std::size_t end = rest.find('"', 1);
            if (end != std::string::npos) { c.unit = rest.substr(1, end - 1); }
        }
    }
    return c;
}

std::string readFile(const std::string &path)
{
    std::ifstream in(path.c_str());
    if (!in.good()) { return std::string(); }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Bounded slice between two markers — enough for the fixed layout of
// sim_core.js and independent of whitespace/pretty-printing details.
std::string slice(const std::string &text, const std::string &from,
                  const std::string &to)
{
    const std::size_t a = text.find(from);
    if (a == std::string::npos) { return std::string(); }
    const std::size_t b = to.empty() ? text.size() : text.find(to, a + from.size());
    if (b == std::string::npos) { return std::string(); }
    return text.substr(a, b - a);
}

std::string jsEntry(const std::string &block, const std::string &field)
{
    const std::string needle = field + ": {";
    const std::size_t a = block.find(needle);
    if (a == std::string::npos) { return std::string(); }
    const std::size_t b = block.find("},", a + needle.size());
    if (b == std::string::npos) { return std::string(); }
    return block.substr(a, b + 2 - a);
}

bool has(const std::string &text, const std::string &needle)
{
    return text.find(needle) != std::string::npos;
}

// Parse the fixed raw key list of one source into a map keyed by SEMANTIC name.
std::map<std::string, Claim> claimsBySemanticName(const std::string &json,
                                                  const std::string &source,
                                                  const char *const *rawKeys)
{
    std::map<std::string, Claim> out;
    for (const char *const *k = rawKeys; *k != nullptr; ++k) {
        const Claim c = parseClaim(json, *k);
        if (c.found) { out[semanticName(source, *k)] = c; }
    }
    return out;
}

void checkProvenanceEntry(const std::string &block, const std::string &field,
                          bool measured, bool fitted, const std::string &valueToken)
{
    const std::string entry = jsEntry(block, field);
    check(!entry.empty(), std::string("MODEL_PROVENANCE.") + field + " present");
    if (entry.empty()) { return; }
    check(has(entry, measured ? "measured: true" : "measured: false"),
          field + ": measured=" + (measured ? "true" : "false"));
    check(has(entry, fitted ? "fitted: true" : "fitted: false"),
          field + ": fitted=" + (fitted ? "true" : "false"));
    if (!valueToken.empty()) {
        check(has(entry, valueToken), field + ": value " + valueToken);
    }
}

} // namespace

// Verbatim snapshots of the two real sources.  Paths are supplied by CMake so
// the test works from any build directory; the defaults only document them.
#ifndef GOEN220_ROUND2_JSON
#define GOEN220_ROUND2_JSON "data/model_round2.json"
#endif
#ifndef GOEN220_INSERVICE_JSON
#define GOEN220_INSERVICE_JSON "data/platform_model.json"
#endif

int main()
{
    using namespace goen220_test;

    const std::string json(kRound2Excerpt);

    Field dt, quant, statusPoll, statusReply, replyP95, gapP95, gapMax, count;
    Field flip, tv;
    check(parseField(json, "dtS", dt) && dt.valid && dt.n == 749 && near(dt.value, 0.02),
          "model_round2.json: dtS valid=true, n=749, value=0.02");
    check(parseField(json, "angleQuantDeg", quant) && quant.valid &&
          quant.n == 428 && near(quant.value, 0.00067),
          "model_round2.json: angleQuantDeg valid=true, n=428, value=0.00067");
    check(parseField(json, "statusPollMs", statusPoll) && statusPoll.valid &&
          statusPoll.n == 4968 && near(statusPoll.value, 16.0) &&
          parseField(json, "statusReplyMs", statusReply) && statusReply.valid &&
          statusReply.n == 626 && near(statusReply.value, 16.0),
          "model_round2.json: STATUS poll/reply measured 16/16 ms");
    check(parseField(json, "statusReplyP95Ms", replyP95) && replyP95.valid &&
          near(replyP95.value, 60.0) &&
          parseField(json, "statusGapP95Ms", gapP95) && gapP95.valid &&
          near(gapP95.value, 22.0) &&
          parseField(json, "statusGapMaxMs", gapMax) && gapMax.valid &&
          near(gapMax.value, 49.0),
          "model_round2.json: STATUS p95/max measured 60/22/49 ms");
    check(parseField(json, "statusReplyCount", count) && count.valid && count.n == 626,
          "model_round2.json: statusReplyCount valid=true, n=626");
    check(parseField(json, "metricCmdFlip", flip) && flip.valid && flip.n == 5 &&
          near(flip.value, 1.0) &&
          parseField(json, "metricTvDegS", tv) && tv.valid && tv.n == 5 &&
          near(tv.value, 5.1),
          "model_round2.json: METRIC cmdFlip=1 / TV=5.1 measured (n=5)");

    // Every unmeasured model constant must still be null/invalid in the dump.
    const char *unmeasured[] = {
        "delayTicks", "rateTauS", "resonanceWn", "resonanceZeta",
        "biasYawDegS", "biasPitchDegS", "cmdLimitDegS", "crossCoupling", "dir"
    };
    for (const char *key : unmeasured) {
        Field f;
        const bool ok = parseField(json, key, f);
        check(ok && !f.valid && !f.hasValue && f.n == 0,
              std::string("model_round2.json: ") + key + " NOT measured (valid=false, null)");
    }

    // --- Cross-source gate: compare by SEMANTIC NAME, keep the 25% gate ------
    // Both sources are real. If both claim measured=true for the SAME quantity
    // and differ >25 %, this test FAILs with both values. The in-service marker
    // metrics are renamed first: they are not the R26 TX interval / reply, so
    // cross-comparing them would be a false conflict, not a measurement.
    // The same precedent now applies to quantDeg: the producer publishes its
    // STATUS-frame |delta angle| as `angleStatusIncrementDeg`, a DIFFERENT
    // observable from R26 `angleQuantDeg` (the 6-digit textual angle quantum).
    // They map to distinct semantic names, so NO dual-measured comparison and
    // NO conflict exists for them. The 25% gate below is UNCHANGED.
    const std::string r26 = readFile(GOEN220_ROUND2_JSON);
    const std::string svc = readFile(GOEN220_INSERVICE_JSON);
    check(!r26.empty(), std::string("R26 snapshot readable: ") + GOEN220_ROUND2_JSON);
    check(!svc.empty(), std::string("in-service snapshot readable: ") + GOEN220_INSERVICE_JSON);
    if (!r26.empty() && !svc.empty()) {
        check(has(svc, "\"angleStatusIncrementDeg\": {") &&
              !has(svc, "\"angleQuantDeg\": {"),
              "in-service: producer renamed the STATUS increment alias (no dual quantum compare)");
        const char *r26Raw[] = {
            "dtS", "angleQuantDeg", "delayTicks", "rateTauS", "resonanceWn",
            "resonanceZeta", "biasYawDegS", "biasPitchDegS", "cmdLimitDegS",
            "crossCoupling", "dir", "statusPollMs", "statusReplyMs", nullptr
        };
        const char *svcRaw[] = {
            "dtMs", "angleStatusIncrementDeg", "delayTicks", "rateTauS", "resonanceWn",
            "resonanceZeta", "biasYawDegS", "biasPitchDegS", "cmdLimitDegS",
            "crossCoupling", "dir", "statusPollMs", "statusReplyMs", nullptr
        };
        const std::map<std::string, Claim> aMap =
            claimsBySemanticName(r26, "r26", r26Raw);
        const std::map<std::string, Claim> bMap =
            claimsBySemanticName(svc, "svc", svcRaw);
        check(bMap.count("statusGapInternalMs") == 1 &&
              bMap.count("statusReplyProxyMs") == 1 &&
              bMap.count("statusPollMs") == 0 && bMap.count("statusReplyMs") == 0,
              "in-service marker metrics mapped to distinct semantic names (no cross-quantity compare)");
        // NO dual-measured conflict exists for the quantization value: the
        // producer renamed its STATUS-frame increment to
        // angleStatusIncrementDeg, a DIFFERENT observable from R26
        // angleQuantDeg. The 25% gate below is UNCHANGED for genuinely
        // dual-measured fields; it simply never applies to this pair.
        int conflicts = 0;
        for (const auto &entry : aMap) {
            const std::string &name = entry.first;
            const auto it = bMap.find(name);
            if (it == bMap.end()) {
                std::cout << "INFO " << name << " is single-source; no dual comparison\n";
                continue;
            }
            const Claim &a = entry.second;
            const Claim &b = it->second;
            // Only a DUAL measured claim is a conflict: one fitted source is
            // not evidence about the board and must not be compared.
            if (!a.measured || !b.measured || !a.hasValue || !b.hasValue) { continue; }
            // R26 records dtS in seconds, the in-service dump in ms: compare in
            // ms, without editing either JSON or any model constant.
            double av = a.value, bv = b.value;
            if (name == "dtS") {
                if (a.unit == "s") { av *= 1000.0; }
                if (b.unit == "s") { bv *= 1000.0; }
            }
            const double scale = std::max({std::fabs(av), std::fabs(bv), 1e-12});
            const double rel = std::fabs(av - bv) / scale;
            std::ostringstream msg;
            msg << "dual-measured field " << name << " within 25% (ms-normalised): R26="
                << av << " (raw " << a.value << " " << a.unit << ", n=" << a.n
                << ", source='" << a.source << "'), in-service=" << bv
                << " (raw " << b.value << " " << b.unit << ", n=" << b.n
                << ", source='" << b.source << "'), relative diff=" << 100.0 * rel << "%";
            if (rel <= 0.25) {
                check(true, msg.str());
                continue;
            }
            // The 25% gate above is the ONLY verdict here. R26 angleQuantDeg and
            // in-service angleStatusIncrementDeg are different observables and
            // were mapped to distinct semantic names, so they never reach this
            // branch; no special-case "explained" exemption is needed or kept.
            check(false, msg.str());
            ++conflicts;
        }
        std::cout << "INFO dual-measured conflicts (unresolved by design): "
                  << conflicts << "\n";
    }

    // --- C++ plant: measured constants applied, fitted constants marked ------
    check(near(gsp_board::kControlDtS, dt.value) && gsp_board::kDtProv.measured &&
          !gsp_board::kDtProv.fitted && gsp_board::kDtProv.n == dt.n,
          "gsp_plant_sim.h: dt=0.020 applied, provenance measured=true");
    check(near(gsp_board::kAngleQuantDeg, quant.value) &&
          gsp_board::kAngleQuantProv.measured && !gsp_board::kAngleQuantProv.fitted &&
          gsp_board::kAngleQuantProv.n == quant.n,
          "gsp_plant_sim.h: angleQuantDeg=0.00067 applied, provenance measured=true");
    check(!gsp_board::kAngleQuantProv.conflict &&
          !gsp_board::kDtProv.conflict,
          "gsp_plant_sim.h: R26 quantum is the single authority, no stale dual-measured conflict");
    check(near(gsp_board::kStatusGapInternalMs, 24.0) &&
          near(gsp_board::kStatusReplyProxyMs, 24.0),
          "gsp_plant_sim.h: in-service marker metrics disclosed as different quantities");
    const GspPlantConfig cfg = GspPlantConfig::defaults();
    check(near(cfg.dtS, 0.020) && near(cfg.angleQuantDeg, 0.00067),
          "GspPlantConfig::defaults() carries the two measured values");

    check(gsp_board::kCommandDelayTicks == 5 && near(gsp_board::kCommandDelayS, 0.100) &&
          !gsp_board::kDelayProv.measured && gsp_board::kDelayProv.fitted &&
          gsp_board::kDelayProv.n == 0,
          "gsp_plant_sim.h: delay=5 ticks marked fitted=true, measured=false");
    check(near(gsp_board::kRateTauS, 0.06) &&
          !gsp_board::kTauProv.measured && gsp_board::kTauProv.fitted &&
          gsp_board::kTauProv.n == 0,
          "gsp_plant_sim.h: tau=0.06 s marked fitted=true, measured=false");
    check(near(gsp_board::kResonanceHz, 4.0) && near(gsp_board::kResonanceWn, 25.0) &&
          near(gsp_board::kResonanceZeta, 0.30) &&
          !gsp_board::kResonanceProv.measured && gsp_board::kResonanceProv.fitted &&
          gsp_board::kResonanceProv.n == 0,
          "gsp_plant_sim.h: resonance 4 Hz/zeta=0.30 marked fitted (n=2 result NOT applied)");
    check(near(gsp_board::kBiasYawDegS, +0.627131) &&
          near(gsp_board::kBiasPitchDegS, -0.307684) &&
          !gsp_board::kBiasProv.measured && gsp_board::kBiasProv.fitted &&
          gsp_board::kBiasProv.n == 0,
          "gsp_plant_sim.h: bias values marked fitted (diagnostic only)");
    check(near(gsp_board::kCmdLimitDegS, 30.0) && !gsp_board::kCmdLimitProv.measured &&
          gsp_board::kCmdLimitProv.fitted &&
          near(gsp_board::kCrossCoupling, 0.0) && !gsp_board::kCouplingProv.measured &&
          gsp_board::kCouplingProv.fitted &&
          near(gsp_board::kDir, +1.0) && !gsp_board::kDirProv.measured &&
          gsp_board::kDirProv.fitted,
          "gsp_plant_sim.h: cmdLimit/crossCoupling/dir marked fitted=true, measured=false");

    // --- JavaScript model ---------------------------------------------------
#ifndef GOEN220_SIM_CORE_JS
#define GOEN220_SIM_CORE_JS "../visualization/sim_core.js"
#endif
    const std::string js = readFile(GOEN220_SIM_CORE_JS);
    check(!js.empty(), std::string("sim_core.js readable: ") + GOEN220_SIM_CORE_JS);
    if (js.empty()) { return (g_failures == 0) ? 0 : 1; }

    const std::string provBlock = slice(js, "var MODEL_PROVENANCE = {",
                                        "/* Defaults from production auto_tuner.h");
    const std::string platformBlock = slice(js, "rk3588_mali: {", "x86_pocl: {");
    const std::string estimated = slice(platformBlock, "estimated: {", "measured: {");
    const std::string measured = slice(platformBlock, "measured: {", "fitted: {");
    check(!provBlock.empty() && !platformBlock.empty() && !estimated.empty() &&
          !measured.empty(),
          "sim_core.js: PROVENANCE / PLATFORMS / estimated / measured blocks found");

    // Measured fields: flags removed from `estimated`, present in `measured`.
    checkProvenanceEntry(provBlock, "dtMs", true, false, "value: 20");
    checkProvenanceEntry(provBlock, "quantDeg", true, false, "value: 0.00067");
    const std::string quantEntry = jsEntry(provBlock, "quantDeg");
    check(has(quantEntry, "value: 0.00067") &&
          has(quantEntry, "authority:") && has(quantEntry, "R26") &&
          !has(quantEntry, "conflict: true") &&
          !has(quantEntry, "conflictInServiceValueDeg") &&
          !has(quantEntry, "quantDegInService"),
          "sim_core.js: quantDeg is single-authority R26, stale dual conflict/alt disclosure removed");
    check(!has(provBlock, "explained: true") &&
          !has(provBlock, "relativeDiffPct:") &&
          has(provBlock, "measuredFieldConflicts: []"),
          "sim_core.js: no stale explained/relativeDiffPct; measuredFieldConflicts empty");
    checkProvenanceEntry(provBlock, "statusPollMs", true, false, "value: 16");
    checkProvenanceEntry(provBlock, "statusReplyMs", true, false, "value: 16");
    checkProvenanceEntry(provBlock, "statusGapInternalMs", true, false, "value: 24");
    checkProvenanceEntry(provBlock, "statusReplyProxyMs", true, false, "value: 24");
    check(has(js, "statusGapInternalMs: \"in-service internal STATUS marker gaps") &&
          has(js, "statusReplyProxyMs: \"in-service first motor-angle change after STATUS") &&
          has(js, "R26 statusPollMs=16 / statusReplyMs=16 stay"),
          "sim_core.js: R26 TX/reply stay authoritative; in-service proxies are disclosed, not substituted");
    checkProvenanceEntry(provBlock, "statusReplyP95Ms", true, false, "value: 60");
    checkProvenanceEntry(provBlock, "statusGapP95Ms", true, false, "value: 22");
    checkProvenanceEntry(provBlock, "statusGapMaxMs", true, false, "value: 49");
    checkProvenanceEntry(provBlock, "statusReplyCount", true, false, "value: 626");
    checkProvenanceEntry(provBlock, "metricCmdFlip", true, false, "value: 1");
    checkProvenanceEntry(provBlock, "metricTvDegS", true, false, "value: 5.1");

    check(!has(estimated, "statusReplyMs") && !has(estimated, "statusPollMs") &&
          !has(estimated, "statusReplyP95Ms") && !has(estimated, "statusGapP95Ms") &&
          !has(estimated, "statusGapMaxMs"),
          "PLATFORMS.rk3588_mali.estimated: no measured STATUS field");
    check(has(platformBlock, "statusPollMs: 16") &&
          has(platformBlock, "statusReplyMs: 16") &&
          has(platformBlock, "statusReplyP95Ms: 60") &&
          has(platformBlock, "statusGapP95Ms: 22") &&
          has(platformBlock, "statusGapMaxMs: 49") &&
          has(platformBlock, "statusReplyCount: 626"),
          "PLATFORMS.rk3588_mali: all measured STATUS timings applied");
    check(has(measured, "statusReplyMs:") && has(measured, "fitted: false") &&
          has(measured, "valid: true"),
          "PLATFORMS.rk3588_mali.measured: statusReplyMs fitted=false, valid=true");

    // Unmeasured fields: explicit fitted:true / measured:false everywhere.
    checkProvenanceEntry(provBlock, "delayMs", false, true, "value: 100");
    checkProvenanceEntry(provBlock, "tauMs", false, true, "value: 60");
    checkProvenanceEntry(provBlock, "resHz", false, true, "value: 4");
    checkProvenanceEntry(provBlock, "zeta", false, true, "value: 0.3");
    checkProvenanceEntry(provBlock, "biasYaw", false, true, "value: 0.627131");
    checkProvenanceEntry(provBlock, "biasPitch", false, true, "value: -0.307684");
    checkProvenanceEntry(provBlock, "slewDegS", false, true, "value: 30");
    checkProvenanceEntry(provBlock, "accelDegS2", false, true, "value: 200");
    checkProvenanceEntry(provBlock, "aReal", false, true, "value: null");
    checkProvenanceEntry(provBlock, "vmaxDegS", false, true, "value: 30");
    checkProvenanceEntry(provBlock, "crossCoupling", false, true, "value: 0");
    checkProvenanceEntry(provBlock, "dir", false, true, "value: 1");
    check(has(estimated, "delayMs: true") && has(estimated, "loopJitterMs: true") &&
          has(platformBlock, "fitted: {") &&
          has(slice(platformBlock, "fitted: {", "notes:"), "measured: false"),
          "PLATFORMS.rk3588_mali.fitted: unmeasured fields marked measured=false");

    // The 30-vs-200 conflict is disclosed, not silently resolved.
    check(has(js, "a_assumption: {") && has(js, "a_measured: false") &&
          has(js, "accelDegS2=200 (formula, NOT measured)") &&
          has(js, "accelDegS2: 200") && has(js, "slewDegS: 30") &&
          has(js, "tMinAtSlewRampMs"),
          "theoreticalMin(): a_assumption discloses 200 vs ~30 deg/s^2 conflict");
    check(has(js, "deadTimeParts:") && has(js, "deadTimeWorstCaseMs:") &&
          has(js, "statusPollMs is the request interval") &&
          has(js, "p95/max are diagnostics only"),
          "theoreticalMin(): STATUS timings documented in deadTimeMs breakdown");

    // Time thresholds are *not* part of this consistency test: only assert
    // they were not edited while making the model honest.
    check(has(js, "\"maxOverheadPct\", 50") && has(js, "\"finalTolDeg\", 2"),
          "boundCheck(): 50 % overhead / 2 deg thresholds unchanged");

    if (g_failures == 0) {
        std::cout << "ALL CONSISTENCY CHECKS PASSED\n";
    } else {
        std::cout << "CONSISTENCY FAILURES: " << g_failures << "\n";
    }
    return (g_failures == 0) ? 0 : 1;
}
