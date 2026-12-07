// ═══════════════════════════════════════════════════════════════════════════
//  HOST validation runner for the GPU sweep — compiles the SHARED core header
//  gsp_sweep_core.h (no modification) with the host compiler.
//
//  This is the apples-to-apples CPU reference for the CUDA worker: same
//  reduced-order plant, same controller, same three moves, same metrics and
//  the same gsweep::scoreOf()/allHardOk() used on the device.
//  cpu_ref.cpp is the complementary byte-exact replay of the real production
//  loop (integration harness); the honest deltas between the two are listed
//  in SWEEP_SPEC.md.
//
//  Build/run: Software/tests/gpu_sweep/run_cpu_core_ref.sh [--kp=..] ...
//  No Qt, no board, no production/test/QML file is modified.
// ═══════════════════════════════════════════════════════════════════════════
// math.h exposes the unqualified ::isfinite used by the shared CUDA header
// when it is compiled on the host (CUDA provides it in the global namespace).
#include <math.h>
#include "gsp_sweep_core.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Row {
    gsweep::Params p{};
    const char *plant = "fitted";
    gsweep::SweepResult m{};
    bool hardOk = false;
    float score = 0.0f;
};

// Verbatim copies of gsp_sweep.cu::buildSinglePhaseGrid() / buildTwoPhaseGrid()
// so the host replay evaluates EXACTLY the same candidates in the same float
// arithmetic (including accumulated float error in the 0.05 increments).
std::vector<gsweep::Params> gpuGridA()
{
    std::vector<gsweep::Params> v;
    for (float kp = 1.0f; kp <= 10.0f + 1e-4f; kp += 0.5f)
        for (float kd = 0.0f; kd <= 8.0f + 1e-4f; kd += 0.5f)
            for (float c = 0.0f; c <= 0.5f + 1e-4f; c += 0.05f)
                for (float ff = 0.3f; ff <= 1.0f + 1e-4f; ff += 0.05f)
                    v.push_back(gsweep::Params{kp, kd, c, ff, 0.0f, 1.0f, 1.0f});
    return v;
}

std::vector<gsweep::Params> gpuGridB()
{
    std::vector<gsweep::Params> v;
    for (float db = 0.5f; db <= 6.0f + 1e-4f; db += 0.25f)
        for (float skp = 0.3f; skp <= 0.5f + 1e-4f; skp += 0.05f)
            for (float skd = 1.0f; skd <= 3.0f + 1e-4f; skd += 0.25f)
                for (float ff = 0.3f; ff <= 1.0f + 1e-4f; ff += 0.05f)
                    for (float c = 0.0f; c <= 0.5f + 1e-4f; c += 0.05f)
                        v.push_back(gsweep::Params{5.0f, 0.0f, c, ff, db, skp, skd});
    return v;
}

std::vector<double> parseList(const std::string &s)
{
    std::vector<double> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (item.empty()) continue;
        out.push_back(std::stod(item));
    }
    if (out.empty()) out.push_back(0.0);
    return out;
}

void usage()
{
    std::puts("usage: cpu_ref_core [--kp=..] [--kd=..] [--c=..] [--ff=..] "
              "[--dbrake=..] [--slowkp=..] [--slowkd=..] "
              "[--plant=fitted|measured|both] [--json=path]");
    std::puts("ff here is the TRACKER velocity-FF gain Kff of gsp_sweep_core.h "
              "(NOT the profile-feed multiplier of cpu_ref.cpp).");
    std::puts("defaults (single phase): kp=0.5,1,2,3,5,8 kd=0,2,4,6 "
              "c=0,0.05,0.1,0.2,0.5 ff=0,0.5,1,2,4 dbrake=0 slowkp=1 slowkd=1 "
              "plant=fitted");
}

void writeJson(const std::string &path, const std::vector<Row> &rows)
{
    std::ofstream f(path);
    if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); return; }
    f << "{\n  \"core\": \"gsp_sweep_core.h compiled on host (same code as CUDA)\",\n"
      << "  \"thresholds\": {\"perp\":" << gsweep::kThPerp
      << ",\"dZflip\":" << gsweep::kThDzFlip
      << ",\"finalErr\":" << gsweep::kThFinal
      << ",\"over\":" << gsweep::kThOverE2E
      << ",\"cmdFlip\":" << gsweep::kThCmdFlip
      << ",\"tv\":" << gsweep::kThTV << "},\n  \"results\": [\n";
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Row &r = rows[i];
        f << "    {\"plant\":\"" << r.plant << "\",\"kp\":" << r.p.kp
          << ",\"kd\":" << r.p.kd << ",\"c\":" << r.p.C << ",\"ff\":" << r.p.ff
          << ",\"hardOk\":" << (r.hardOk ? 1 : 0) << ",\"score\":" << r.score
          << ",\"perpDev\":" << r.m.perpDev << ",\"dZflip\":" << r.m.dzFlips
          << ",\"finalErr\":" << r.m.finalErr << ",\"over\":" << r.m.over
          << ",\"cmdFlip\":" << r.m.cmdFlip << ",\"tv\":" << r.m.tv
          << ",\"pathRatio\":" << r.m.pathRatio
          << ",\"perpBrakeMax\":" << r.m.perpBrakeMax
          << ",\"perpRise\":" << r.m.perpRise
          << ",\"dBrake\":" << r.p.dBrake
          << ",\"slowKpMul\":" << r.p.slowKpMul
          << ",\"slowKdMul\":" << r.p.slowKdMul << "}"
          << (i + 1 == rows.size() ? "\n" : ",\n");
    }
    f << "  ]\n}\n";
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<double> kps = {0.5, 1.0, 2.0, 3.0, 5.0, 8.0};
    std::vector<double> kds = {0.0, 2.0, 4.0, 6.0};
    std::vector<double> cs  = {0.0, 0.05, 0.1, 0.2, 0.5};
    std::vector<double> ffs = {0.0, 0.5, 1.0, 2.0, 4.0};
    std::vector<double> dbs = {0.0};       // 0 = single phase (task's 4-knob sweep)
    std::vector<double> skps = {1.0};      // neutral slow-phase multipliers
    std::vector<double> skds = {1.0};
    std::string plant = "fitted";
    std::string jsonPath;
    std::string gpuGrid;             // A | B | both — exact grids of gsp_sweep.cu
    std::string rank = "hard";       // hard | score
    bool quiet = false;

    for (int i = 1; i < argc; ++i) {
        const std::string a(argv[i]);
        auto value = [&a](const char *prefix) -> std::string {
            const std::string p(prefix);
            if (a.rfind(p, 0) == 0 && a.size() > p.size() && a[p.size()] == '=')
                return a.substr(p.size() + 1);
            return {};
        };
        if (!value("--kp").empty())   kps = parseList(value("--kp"));
        else if (!value("--kd").empty()) kds = parseList(value("--kd"));
        else if (!value("--c").empty())  cs = parseList(value("--c"));
        else if (!value("--cc").empty()) cs = parseList(value("--cc"));
        else if (!value("--cross").empty()) cs = parseList(value("--cross"));
        else if (!value("--ff").empty()) ffs = parseList(value("--ff"));
        else if (!value("--kff").empty()) ffs = parseList(value("--kff"));
        else if (!value("--dbrake").empty()) dbs = parseList(value("--dbrake"));
        else if (!value("--slowkp").empty()) skps = parseList(value("--slowkp"));
        else if (!value("--slowkd").empty()) skds = parseList(value("--slowkd"));
        else if (!value("--plant").empty()) plant = value("--plant");
        else if (!value("--gpu-grid").empty()) gpuGrid = value("--gpu-grid");
        else if (!value("--rank").empty()) rank = value("--rank");
        else if (a == "--quiet") quiet = true;
        else if (!value("--json").empty()) jsonPath = value("--json");
        else if (a == "--help" || a == "-h") { usage(); return 0; }
        else { usage(); return 2; }
    }
    if (plant != "fitted" && plant != "measured" && plant != "both") {
        usage(); return 2;
    }
    if (!gpuGrid.empty() && gpuGrid != "A" && gpuGrid != "B" && gpuGrid != "both") {
        usage(); return 2;
    }
    if (!gpuGrid.empty()) { quiet = true; rank = "score"; }  // match GPU output

    std::vector<gsweep::PlantCfg> plants;
    std::vector<const char *> plantNames;
    if (plant == "fitted" || plant == "both") {
        plants.push_back(gsweep::fittedPlant()); plantNames.push_back("fitted");
    }
    if (plant == "measured" || plant == "both") {
        plants.push_back(gsweep::measuredPlant()); plantNames.push_back("measured");
    }

    std::vector<gsweep::Params> grid;
    if (gpuGrid == "A") grid = gpuGridA();
    else if (gpuGrid == "B") grid = gpuGridB();
    else if (gpuGrid == "both") {
        grid = gpuGridA();
        const auto b = gpuGridB();
        grid.insert(grid.end(), b.begin(), b.end());
    } else {
        for (double kp : kps)
            for (double kd : kds)
                for (double c : cs)
                    for (double ff : ffs)
                        for (double db : dbs)
                            for (double skp : skps)
                                for (double skd : skds)
                                    grid.push_back(gsweep::Params{
                                        float(kp), float(kd), float(c), float(ff),
                                        float(db), float(skp), float(skd)});
    }

    const auto t0 = std::chrono::steady_clock::now();
    std::vector<Row> rows;
    rows.reserve(plants.size() * grid.size());
    for (std::size_t ip = 0; ip < plants.size(); ++ip)
        for (const gsweep::Params &p : grid) {
            Row r;
            r.plant = plantNames[ip];
            r.p = p;
            r.m = gsweep::evaluate(r.p, plants[ip]);
            r.hardOk = gsweep::allHardOk(r.m);
            r.score = gsweep::scoreOf(r.m);
            rows.push_back(r);
        }
    const auto t1 = std::chrono::steady_clock::now();
    const double secs = std::chrono::duration<double>(t1 - t0).count();

    std::printf("CPU CORE SWEEP (gsp_sweep_core.h on host): plant=%s, grid=%s, "
                "%zu kp x %zu kd x %zu c x %zu ff x %zu dBrake x %zu slowKp x %zu slowKd "
                "= %zu candidates, %.3f s (%.0f candidates/s)\n",
                plant.c_str(), gpuGrid.empty() ? "custom" : gpuGrid.c_str(),
                gpuGrid.empty() ? kps.size() : grid.size(),
                gpuGrid.empty() ? kds.size() : 1,
                gpuGrid.empty() ? cs.size() : 1,
                gpuGrid.empty() ? ffs.size() : 1,
                gpuGrid.empty() ? dbs.size() : 1,
                gpuGrid.empty() ? skps.size() : 1,
                gpuGrid.empty() ? skds.size() : 1,
                rows.size(), secs,
                secs > 0.0 ? double(rows.size()) / secs : 0.0);
    std::printf("HARD: perp<=%.1f dZflip<=%d over<=%.1f finalErr<=%.1f "
                "cmdFlip<=%d TV<=%.0f perpRise<=%d pathRatio>=0.90\n",
                double(gsweep::kThPerp), gsweep::kThDzFlip,
                double(gsweep::kThOverE2E), double(gsweep::kThFinal),
                gsweep::kThCmdFlip, double(gsweep::kThTV), gsweep::kThPerpRise);

    if (quiet)
        std::printf("(per-candidate RESULT lines suppressed: --quiet / --gpu-grid)\n");
    for (const Row &r : rows) {
        if (quiet) break;
        std::printf("RESULT plant=%s kp=%g kd=%g c=%g ff=%g dBrake=%g slowKp=%g "
                    "slowKd=%g hard=%d score=%.5f perp=%.4f dZflip=%d over=%.4f "
                    "finalErr=%.4f cmdFlip=%d tv=%.2f pathRatio=%.4f "
                    "perpBrakeMax=%.4f perpRise=%d\n",
                    r.plant, r.p.kp, r.p.kd, r.p.C, r.p.ff, r.p.dBrake,
                    r.p.slowKpMul, r.p.slowKdMul, int(r.hardOk), r.score,
                    r.m.perpDev, r.m.dzFlips, r.m.over, r.m.finalErr,
                    r.m.cmdFlip, r.m.tv, r.m.pathRatio,
                    r.m.perpBrakeMax, r.m.perpRise);
    }

    const bool rankByScore = (rank == "score");
    std::map<std::string, std::vector<const Row*>> groups;
    for (const Row &r : rows) {
        const std::string stage = gpuGrid.empty() ? "custom"
                                  : (r.p.dBrake > 0.0f ? "B" : "A");
        groups[std::string(r.plant) + "/" + stage].push_back(&r);
    }
    for (auto &kv : groups) {
        auto &top = kv.second;
        std::stable_sort(top.begin(), top.end(), [rankByScore](const Row *a, const Row *b) {
            if (rankByScore) return a->score < b->score;   // matches gsp_sweep.cu
            if (a->hardOk != b->hardOk) return a->hardOk > b->hardOk;
            if (a->score != b->score) return a->score < b->score;
            return false;
        });
        std::printf("\nTOP-10 %-12s (%zu candidates; %s):\n", kv.first.c_str(),
                    top.size(), rankByScore ? "gsweep::scoreOf asc, as in gsp_sweep.cu"
                                            : "hard passes first, then score asc");
        std::printf("%3s %-22s %5s %5s %5s %6s %10s %9s %5s %9s %9s %7s %8s "
                    "%9s %8s\n",
                    "#", "Kp/Kd/C/Kff", "db", "skp", "skd", "hard", "score",
                    "perp", "dZ", "over", "finalErr", "flip", "TV", "path", "pRise");
        for (std::size_t i = 0; i < std::min<std::size_t>(10, top.size()); ++i) {
            const Row &r = *top[i];
            std::ostringstream pp;
            pp << r.p.kp << "/" << r.p.kd << "/" << r.p.C << "/" << r.p.ff;
            std::printf("%3zu %-22s %5g %5g %5g %6d %10.5f %9.4f %5d %9.4f "
                        "%9.4f %7d %8.2f %9.4f %8d\n",
                        i + 1, pp.str().c_str(), r.p.dBrake, r.p.slowKpMul,
                        r.p.slowKdMul, int(r.hardOk), r.score, r.m.perpDev,
                        r.m.dzFlips, r.m.over, r.m.finalErr, r.m.cmdFlip,
                        r.m.tv, r.m.pathRatio, r.m.perpRise);
        }
    }
    std::printf("hard passes: %zu / %zu\n",
                std::count_if(rows.begin(), rows.end(),
                              [](const Row &r) { return r.hardOk; }), rows.size());
    if (!jsonPath.empty()) writeJson(jsonPath, rows);
    return 0;
}
