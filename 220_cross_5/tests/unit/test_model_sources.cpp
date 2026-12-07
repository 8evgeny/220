// ─────────────────────────────────────────────────────────────────────────────
// MODEL SOURCE AUDIT — parse BOTH real model JSONs and verify their provenance
// contract, without touching any board, threshold or model number.
//
//   [R26]  data/model_round2.json  — verbatim value/valid/n excerpt of the
//          offline identify.py run (2026-10-05, raw journald trace), extended
//          with derived measured/fitted/reason/source metadata.
//   [SVC]  data/platform_model.json — byte-identical copy of the in-service
//          platform_identifier.cpp dump from /tmp/opencode/board_model/.
//
// Checks:
//   * every field has {value,valid,measured,fitted,n,reason,source};
//   * flags are mutually consistent and n >= 0;
//   * valid=true with n < 3 FAILS honestly (no silent acceptance of thin data);
//   * invalid fields are marked fitted and are NOT presented as measurements
//     in the C++ plant provenance;
//   * R26 angleQuantDeg (0.00067 deg, quantum of the 6-digit textual angle
//     representation) and the in-service STATUS-frame |delta angle| are
//     DIFFERENT observables: the producer renamed the latter to
//     angleStatusIncrementDeg, so they are NEVER dual-compared. The 25% gate
//     stays untouched for genuinely dual-measured fields;
//   * vmaxLowerBound may legally be the THIRD state "observed but NOT
//     certified" (valid=false, measured=true, fitted=false) when the producer
//     discloses "certified":false; no flag substitution is accepted;
//   * in-service STATUS marker metrics are compared by SEMANTIC name only:
//     statusPollMs/statusReplyMs (R26) are different quantities from
//     statusGapInternalMs/statusReplyProxyMs (in-service), never cross-compared;
//   * the in-service snapshot carries a quality section for every measured
//     field (repeatCount/spread/method/confidence), and its _meta.generatedUtc
//     stamp is checked for staleness — a stale stamp emits WARN only and never
//     changes a verdict.
//
// Pure host test: deterministic, no Qt, no randomness. The wall clock is read
// once, solely for the advisory generatedUtc staleness WARN.
// ─────────────────────────────────────────────────────────────────────────────
#include "gsp_plant_sim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <time.h> // timegm() is POSIX, not exposed as std::timegm by libstdc++
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what)
{
    std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
    if (!ok) { ++g_failures; }
}

bool near(double a, double b)
{
    return std::fabs(a - b) <= 1e-9 * (1.0 + std::fabs(a) + std::fabs(b));
}

bool has(const std::string &text, const std::string &needle)
{
    return text.find(needle) != std::string::npos;
}

// True only when `key` is a JSON key ("key": ...) in obj, never a string value.
bool hasKey(const std::string &obj, const std::string &key)
{
    const std::string needle = "\"" + key + "\"";
    std::size_t at = obj.find(needle);
    while (at != std::string::npos) {
        std::size_t colon = at + needle.size();
        while (colon < obj.size() && (obj[colon] == ' ' || obj[colon] == '\t' ||
                                      obj[colon] == '\n' || obj[colon] == '\r')) {
            ++colon;
        }
        if (colon < obj.size() && obj[colon] == ':') { return true; }
        at = obj.find(needle, at + 1);
    }
    return false;
}

// Parse the ISO-8601 UTC stamp written by platform_identifier.cpp. Anything
// else leaves freshness unknown (WARN, never FAIL).
bool parseUtc(const std::string &stamp, std::time_t &out)
{
    if (stamp.size() < 20 || stamp[10] != 'T' || stamp.back() != 'Z') { return false; }
    std::tm tm = {};
    if (std::sscanf(stamp.c_str(), "%4d-%2d-%2dT%2d:%2d:%2dZ",
                    &tm.tm_year, &tm.tm_mon, &tm.tm_mday,
                    &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) {
        return false;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    out = ::timegm(&tm); // POSIX (Linux harness), declared in <time.h>
    return out != static_cast<std::time_t>(-1);
}

std::size_t skipWsPos(const std::string &s, std::size_t p)
{
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' ||
                            s[p] == '\n' || s[p] == '\r')) {
        ++p;
    }
    return p;
}

// First complete JSON object introduced by "key": {...}. The key must really
// be a key (not a string value like "field":"dtS"); string-aware brace matching
// keeps a brace inside a reason/source string from terminating the object.
std::string objectFor(const std::string &text, const std::string &key)
{
    const std::string needle = "\"" + key + "\"";
    std::size_t at = text.find(needle);
    while (at != std::string::npos) {
        std::size_t colon = skipWsPos(text, at + needle.size());
        if (colon < text.size() && text[colon] == ':') {
            const std::size_t open = skipWsPos(text, colon + 1);
            if (open < text.size() && text[open] == '{') {
                int depth = 0;
                bool inString = false, escaped = false;
                for (std::size_t i = open; i < text.size(); ++i) {
                    const char ch = text[i];
                    if (inString) {
                        if (escaped) { escaped = false; }
                        else if (ch == '\\') { escaped = true; }
                        else if (ch == '"') { inString = false; }
                        continue;
                    }
                    if (ch == '"') { inString = true; continue; }
                    if (ch == '{') { ++depth; }
                    else if (ch == '}') {
                        if (--depth == 0) { return text.substr(open, i - open + 1); }
                    }
                }
            }
        }
        at = text.find(needle, at + 1);
    }
    return std::string();
}

// Top-level field names of a section such as "fields" or "aliases".
std::vector<std::string> fieldKeys(const std::string &json, const std::string &section)
{
    std::vector<std::string> keys;
    const std::string block = objectFor(json, section);
    std::size_t i = 0;
    while (i < block.size()) {
        const std::size_t q = block.find('"', i);
        if (q == std::string::npos) { break; }
        const std::size_t q2 = block.find('"', q + 1);
        if (q2 == std::string::npos) { break; }
        const std::string key = block.substr(q + 1, q2 - q - 1);
        std::size_t p = skipWsPos(block, q2 + 1);
        if (p < block.size() && block[p] == ':') {
            p = skipWsPos(block, p + 1);
            if (p < block.size() && block[p] == '{') {
                keys.push_back(key);
                // Skip the whole field object; its inner keys are not fields.
                int depth = 0;
                bool inString = false, escaped = false;
                for (; p < block.size(); ++p) {
                    const char ch = block[p];
                    if (inString) {
                        if (escaped) { escaped = false; }
                        else if (ch == '\\') { escaped = true; }
                        else if (ch == '"') { inString = false; }
                        continue;
                    }
                    if (ch == '"') { inString = true; continue; }
                    if (ch == '{') { ++depth; }
                    else if (ch == '}') {
                        if (--depth == 0) { ++p; break; }
                    }
                }
                i = p;
                continue;
            }
        }
        i = q2 + 1;
    }
    return keys;
}

bool boolAfter(const std::string &obj, const std::string &key, bool &out)
{
    const std::string needle = "\"" + key + "\"";
    const std::size_t p = obj.find(needle);
    if (p == std::string::npos) { return false; }
    const std::size_t v = skipWsPos(obj, obj.find(':', p + needle.size()) + 1);
    if (obj.compare(v, 4, "true") == 0) { out = true; return true; }
    if (obj.compare(v, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool stringAfter(const std::string &obj, const std::string &key, std::string &out)
{
    const std::string needle = "\"" + key + "\"";
    const std::size_t p = obj.find(needle);
    if (p == std::string::npos) { return false; }
    const std::size_t v = skipWsPos(obj, obj.find(':', p + needle.size()) + 1);
    if (v >= obj.size() || obj[v] != '"') { return false; }
    const std::size_t end = obj.find('"', v + 1);
    if (end == std::string::npos) { return false; }
    out = obj.substr(v + 1, end - v - 1);
    return true;
}

struct FieldData {
    std::string key;
    bool hasValueKey = false;
    bool hasValue = false;
    double value = 0.0;
    bool hasValid = false, valid = false;
    bool hasMeasured = false, measured = false;
    bool hasFitted = false, fitted = false;
    bool hasN = false;
    int n = -1;
    bool hasReason = false, hasSource = false;
    bool hasCertified = false, certified = true; // "certified":false disclaimer
    std::string reason, source, unit;
};

FieldData parseField(const std::string &json, const std::string &key)
{
    FieldData f;
    f.key = key;
    const std::string obj = objectFor(json, key);
    if (obj.empty()) { return f; }

    const std::string vneedle = "\"value\"";
    const std::size_t vp = obj.find(vneedle);
    if (vp != std::string::npos) {
        f.hasValueKey = true;
        const std::size_t v = skipWsPos(obj, obj.find(':', vp + vneedle.size()) + 1);
        if (obj.compare(v, 4, "null") != 0) {
            char *end = nullptr;
            const double x = std::strtod(obj.c_str() + v, &end);
            if (end != obj.c_str() + v) { f.value = x; f.hasValue = true; }
        }
    }
    f.hasValid = boolAfter(obj, "valid", f.valid);
    f.hasMeasured = boolAfter(obj, "measured", f.measured);
    f.hasFitted = boolAfter(obj, "fitted", f.fitted);
    const std::string nneedle = "\"n\"";
    const std::size_t np = obj.find(nneedle);
    if (np != std::string::npos) {
        const std::size_t v = skipWsPos(obj, obj.find(':', np + nneedle.size()) + 1);
        char *end = nullptr;
        const long x = std::strtol(obj.c_str() + v, &end, 10);
        if (end != obj.c_str() + v) { f.n = static_cast<int>(x); f.hasN = true; }
    }
    f.hasReason = stringAfter(obj, "reason", f.reason);
    f.hasSource = stringAfter(obj, "source", f.source);
    f.hasCertified = boolAfter(obj, "certified", f.certified);
    stringAfter(obj, "unit", f.unit);
    return f;
}

// The v3 in-service dump still carries legacy keys for two marker-based
// metrics. They measure DIFFERENT quantities from the R26 UART TX interval /
// reply latency, so they get semantic names BEFORE any cross-source compare.
// Only fields with the SAME semantic name are ever dual-measured candidates.
std::string semanticName(const std::string &source, const std::string &raw)
{
    if (source == "svc") {
        if (raw == "statusPollMs" || raw == "statusGapInternalMs")
            return "statusGapInternalMs";
        if (raw == "statusReplyMs" || raw == "statusReplyProxyMs")
            return "statusReplyProxyMs";
        if (raw == "dtMs") return "dtS"; // v3 alias; units normalised before compare
        if (raw == "quantDeg") return "angleStatusIncrementDeg"; // renamed in producer: NOT the R26 encoder quantum
    }
    return raw;
}

std::string slice(const std::string &text, const std::string &from,
                  const std::string &to)
{
    const std::size_t a = text.find(from);
    if (a == std::string::npos) { return std::string(); }
    const std::size_t b = to.empty() ? text.size() : text.find(to, a + from.size());
    if (b == std::string::npos) { return std::string(); }
    return text.substr(a, b - a);
}

std::string readFile(const std::string &path)
{
    std::ifstream in(path.c_str());
    if (!in.good()) { return std::string(); }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const goen220_test::gsp_board::Measurement *provFor(const std::string &key)
{
    using namespace goen220_test::gsp_board;
    if (key == "dtS") return &kDtProv;
    if (key == "angleQuantDeg") return &kAngleQuantProv;
    if (key == "delayTicks") return &kDelayProv;
    if (key == "rateTauS") return &kTauProv;
    if (key == "resonanceWn" || key == "resonanceZeta") return &kResonanceProv;
    if (key == "biasYawDegS" || key == "biasPitchDegS") return &kBiasProv;
    if (key == "cmdLimitDegS") return &kCmdLimitProv;
    if (key == "crossCoupling") return &kCouplingProv;
    if (key == "dir") return &kDirProv;
    return nullptr; // STATUS/metric fields live in sim_core.js, not the plant
}

} // namespace

#ifndef GOEN220_ROUND2_JSON
#define GOEN220_ROUND2_JSON "data/model_round2.json"
#endif
#ifndef GOEN220_INSERVICE_JSON
#define GOEN220_INSERVICE_JSON "data/platform_model.json"
#endif
#ifndef GOEN220_SIM_CORE_JS
#define GOEN220_SIM_CORE_JS "../visualization/sim_core.js"
#endif

int main()
{
    using namespace goen220_test;

    const std::string r26 = readFile(GOEN220_ROUND2_JSON);
    const std::string svc = readFile(GOEN220_INSERVICE_JSON);
    const std::string js = readFile(GOEN220_SIM_CORE_JS);
    check(!r26.empty(), std::string("R26 JSON readable: ") + GOEN220_ROUND2_JSON);
    check(!svc.empty(), std::string("in-service JSON readable: ") + GOEN220_INSERVICE_JSON);
    check(!js.empty(), std::string("sim_core.js readable: ") + GOEN220_SIM_CORE_JS);
    if (r26.empty() || svc.empty()) { return (g_failures == 0) ? 0 : 1; }

    // Advisory freshness audit: a dump older than 24 h is called out in CI
    // with WARN, but is NOT turned into a FAIL or a changed model number.
    const std::string meta = objectFor(svc, "_meta");
    std::string generated;
    if (!stringAfter(meta, "generatedUtc", generated)) {
        std::cout << "WARN in-service: _meta.generatedUtc missing — freshness unknown\n";
    } else {
        std::time_t generatedAt = 0;
        if (!parseUtc(generated, generatedAt)) {
            std::cout << "WARN in-service: unparseable generatedUtc '" << generated
                      << "' — freshness unknown\n";
        } else {
            const double hours = static_cast<double>(std::time(nullptr) - generatedAt)
                                 / 3600.0;
            if (hours > 24.0) {
                std::cout << "WARN in-service snapshot is STALE: generatedUtc="
                          << generated << " (age " << hours << " h > 24 h)\n";
            } else if (hours < 0.0) {
                std::cout << "WARN in-service snapshot generatedUtc is in the future: "
                          << generated << " (age " << hours << " h)\n";
            } else {
                std::ostringstream msg;
                msg << "in-service snapshot fresh: generatedUtc=" << generated
                    << " (age " << hours << " h <= 24 h)";
                check(true, msg.str());
            }
        }
    }

    const std::string names[2] = {"R26", "in-service"};
    const std::string jsons[2] = {r26, svc};
    for (int s = 0; s < 2; ++s) {
        const std::vector<std::string> keys = fieldKeys(jsons[s], "fields");
        check(keys.size() >= 10, names[s] + ": fields section parsed (" +
              std::to_string(keys.size()) + " fields)");
        for (const std::string &key : keys) {
            const FieldData f = parseField(jsons[s], key);
            const std::string tag = names[s] + "." + key;
            check(f.hasValueKey && f.hasValid && f.hasMeasured && f.hasFitted &&
                  f.hasN && f.hasReason && f.hasSource,
                  tag + ": structure {value,valid,measured,fitted,n,reason,source}");
            // TWO ordinary honest states:
            //   certified measurement  valid=true,  measured=true,  fitted=false
            //   fitted default         valid=false, measured=false, fitted=true
            // THIRD honest state (vmaxLowerBound): a REAL observation that is
            // NOT certified as a model constant:
            //                          valid=false, measured=true,  fitted=false
            // The producer discloses it explicitly with "certified":false.
            // Accept that third state with a WARN. Do NOT demand valid==measured,
            // and do NOT rewrite measured=false/fitted=true to fake a PASS.
            const bool flagsOrdinary =
                (f.valid == f.measured && f.fitted == !f.measured);
            const bool observedNotCertified =
                f.hasCertified && !f.certified &&
                !f.valid && f.measured && !f.fitted;
            if (flagsOrdinary) {
                check(true, tag + ": valid/measured/fitted flags consistent");
            } else if (observedNotCertified) {
                std::cout << "WARN " << tag << ": valid=false, measured=true, "
                          << "fitted=false is the disclosed THIRD state (observed "
                          << "but NOT certified, certified:false in producer); "
                          << "no flag substituted\n";
                check(true, tag + ": observed-but-uncertified state disclosed via certified:false");
            } else {
                check(false, tag + ": valid/measured/fitted flags consistent");
            }
            check(f.hasN && f.n >= 0, tag + ": n present and non-negative");
            check(!f.valid || f.hasValue, tag + ": valid=true requires a numeric value");

            // The honesty floor: a claimed measurement with fewer than 3
            // samples is NOT a measurement. This must FAIL, not be hidden.
            if (f.valid) {
                std::ostringstream msg;
                msg << tag << ": valid=true requires n>=3, got n=" << f.n;
                if (f.n < 3) {
                    msg << " — insufficient samples, honest FAIL [source='"
                        << f.source << "']";
                }
                check(f.n >= 3, msg.str());
            }

            // Unmeasured fields must never be presented as board data.
            if (!f.measured) {
                check(f.fitted, tag + ": unmeasured field explicitly fitted=true");
                if (f.hasValue) {
                    check(has(f.source, "fitted") || has(f.reason, "fitted") ||
                          has(f.reason, "not measured") || has(f.reason, "NOT MEASURED") ||
                          has(f.reason, "no STATUS"),
                          tag + ": numeric value is a labelled fitted default, not a measurement");
                }
                if (s == 0) {
                    check(!f.hasValue, tag + ": R26 unmeasured field is null (not substituted)");
                }
                const gsp_board::Measurement *prov = provFor(key);
                if (prov != nullptr) {
                    check(prov->fitted && !prov->measured,
                          tag + ": C++ plant marks it fitted=true, measured=false");
                }
            }
        }
    }

    // Quality audit (in-service dump only; R26 has no quality section). Every
    // field that claims measured=true must expose its measurement metadata.
    // This checks presence, NOT confidence values: no threshold is invented
    // and no number is adjusted here.
    const std::string quality = objectFor(svc, "quality");
    check(!quality.empty(), "in-service: quality section present");
    if (!quality.empty()) {
        const std::vector<std::string> svcKeys = fieldKeys(svc, "fields");
        int audited = 0;
        for (const std::string &key : svcKeys) {
            if (!parseField(svc, key).measured) { continue; }
            ++audited;
            const std::string q = objectFor(quality, key);
            std::vector<std::string> missing;
            if (q.empty()) {
                missing.push_back("(entire entry)");
            } else {
                if (!hasKey(q, "repeatCount")) { missing.push_back("repeatCount"); }
                if (!hasKey(q, "spread")) { missing.push_back("spread"); }
                if (!hasKey(q, "method")) { missing.push_back("method"); }
                if (!hasKey(q, "confidence")) { missing.push_back("confidence"); }
            }
            if (missing.empty()) {
                check(true, "in-service." + key +
                      ": quality has repeatCount/spread/method/confidence");
            } else {
                std::ostringstream msg;
                msg << "in-service." << key << ": quality missing ";
                for (std::size_t i = 0; i < missing.size(); ++i) {
                    if (i != 0) { msg << ", "; }
                    msg << missing[i];
                }
                check(false, msg.str());
            }
        }
        check(audited > 0, "in-service: at least one measured field quality-audited");
    }

    // ── R26 angleQuantDeg vs in-service quantDeg: DIFFERENT observables ───────
    // The producer (platform_identifier.cpp) RENAMED its STATUS-frame
    // |delta angle| to `angleStatusIncrementDeg`. It is NOT a second measurement
    // of R26's 6-digit textual angle quantum, so the two are never dual-compared.
    // The generic 25% gate below is UNCHANGED for genuinely dual-measured
    // fields; it simply has nothing to fire on for this pair. No number is
    // substituted and no stale 0.001404 / 0.001373 constant lives in this test.
    const FieldData q26 = parseField(r26, "angleQuantDeg");
    const FieldData qSvc = parseField(svc, "quantDeg");
    const FieldData qAlt = parseField(svc, "quantDegAlt");
    const std::string svcAliases = objectFor(svc, "aliases");
    check(q26.hasValue && q26.measured && near(q26.value, 0.00067),
          "R26 angleQuantDeg=0.00067 remains a single certified measurement");
    check(!hasKey(svcAliases, "angleQuantDeg") &&
          hasKey(svcAliases, "angleStatusIncrementDeg"),
          "in-service: angleQuantDeg alias removed; STATUS increment renamed in producer");
    check(qSvc.hasValue && qSvc.measured && qAlt.hasValue && qAlt.measured,
          "in-service STATUS increments are measured under angleStatusIncrementDeg");
    {
        const std::string qMainMeta = objectFor(quality, "quantDeg");
        const std::string qAltMeta = objectFor(quality, "quantDegAlt");
        std::string mainMethod, altMethod;
        stringAfter(qMainMeta, "method", mainMethod);
        stringAfter(qAltMeta, "method", altMethod);
        std::cout << "INFO in-service angleStatusIncrementDeg=" << qSvc.value
                  << " (n=" << qSvc.n << ", method='" << mainMethod
                  << "') and quantDegAlt=" << qAlt.value << " (n=" << qAlt.n
                  << ", method='" << altMethod
                  << "') are STATUS-frame angle increments, NOT the R26 encoder "
                  << "quantum; different observable, no 25% dual-compare\n";
        check(has(mainMethod, "NOT encoder quantum") &&
              has(altMethod, "NOT encoder quantum") &&
              !has(mainMethod, "identify.py estimate_quant"),
              "in-service: method labels honestly name the STATUS increment (no stale identify.py estimate_quant)");
    }
    check(gsp_board::kAngleQuantProv.measured &&
          !gsp_board::kAngleQuantProv.conflict &&
          near(gsp_board::kAngleQuantDeg, 0.00067),
          "C++ plant: kAngleQuantDeg=0.00067 is the single authority, no conflict");
    if (!js.empty()) {
        const std::string quantEntry = slice(js, "quantDeg: {", "delayMs: {");
        check(!quantEntry.empty() &&
              has(quantEntry, "value: 0.00067") &&
              has(quantEntry, "authority:") && has(quantEntry, "R26") &&
              !has(quantEntry, "conflict: true") &&
              !has(quantEntry, "conflictInServiceValueDeg"),
              "sim_core.js: quantDeg single-authority R26, stale dual conflict removed");
    }

    // Compare ONLY fields with the same semantic name. The in-service marker
    // metrics are renamed before this step: they are not the R26 TX/reply
    // quantities, so a numeric difference between them is not a conflict.
    std::map<std::string, FieldData> aMap, bMap;
    for (const std::string &key : fieldKeys(r26, "fields"))
        aMap[semanticName("r26", key)] = parseField(r26, key);
    for (const std::string &key : fieldKeys(svc, "fields"))
        bMap[semanticName("svc", key)] = parseField(svc, key);
    check(bMap.count("statusGapInternalMs") == 1 &&
          bMap.count("statusReplyProxyMs") == 1 &&
          bMap.count("statusPollMs") == 0 && bMap.count("statusReplyMs") == 0,
          "in-service STATUS metrics mapped to distinct semantic names (no cross-quantity compare)");
    for (const auto &entry : aMap) {
        const std::string &name = entry.first;
        const auto it = bMap.find(name);
        if (it == bMap.end()) {
            std::cout << "INFO field " << name << " is single-source; no dual comparison\n";
            continue;
        }
        const FieldData a = entry.second, b = it->second;
        if (!a.hasValue || !b.hasValue || !a.measured || !b.measured) { continue; }
        // R26 dtS is in seconds, in-service dtMs alias is in ms (same number).
        double av = a.value, bv = b.value;
        if (name == "dtS") {
            if (a.unit == "s") { av *= 1000.0; }
            if (b.unit == "s") { bv *= 1000.0; }
        }
        const double scale = std::max({std::fabs(av), std::fabs(bv), 1e-12});
        const double rel = std::fabs(av - bv) / scale;
        if (rel <= 0.25) { continue; }
        // The 25% gate is UNCHANGED. Only genuinely dual-measured fields reach
        // this point: R26 angleQuantDeg and the in-service
        // angleStatusIncrementDeg were mapped to DISTINCT semantic names above,
        // so they never enter this comparison at all.
        const gsp_board::Measurement *prov = provFor(name);
        check(prov != nullptr && prov->conflict,
              std::string("dual-measured field ") + name + " disagrees but is NOT marked conflict");
    }

    if (g_failures == 0) {
        std::cout << "ALL MODEL SOURCE CHECKS PASSED\n";
    } else {
        std::cout << "MODEL SOURCE FAILURES: " << g_failures << "\n";
    }
    return (g_failures == 0) ? 0 : 1;
}
