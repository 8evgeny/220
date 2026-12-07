#include "test_harness.hpp"

#include <QCoreApplication>
#include <iostream>

namespace itest {

Counters &counters()
{
    static Counters c;
    return c;
}

namespace {
Counters caseStart;
}

void beginCase(const char *name)
{
    caseStart = counters();
    std::cout << "[case] " << name << '\n';
}

void endCase()
{
    const Counters &c = counters();
    std::cout << "       checks=" << (c.checks - caseStart.checks)
              << " failed=" << (c.failed - caseStart.failed) << '\n';
}

} // namespace itest

// Реализации в отдельных файлах: каждая группа модулей — свой файл.
void test_settings();
void test_cmd_parser();
void test_telemetry();
void test_frame_slot();
void test_pipeline_string_guard();
void test_tracker_autotune_shift();
void test_setpos_chain();
void test_autotune_setpos_e2e();
void test_large_move();

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    itest::beginCase("SettingsManager");
    test_settings();
    itest::endCase();

    itest::beginCase("CMD_Parser");
    test_cmd_parser();
    itest::endCase();

    itest::beginCase("Telemetry");
    test_telemetry();
    itest::endCase();

    itest::beginCase("FrameSlot");
    test_frame_slot();
    itest::endCase();

    itest::beginCase("GST pipeline string (static guard)");
    test_pipeline_string_guard();
    itest::endCase();

    itest::beginCase("Tracker/Autotune identical shifts");
    test_tracker_autotune_shift();
    itest::endCase();

    itest::beginCase("SetPos/HoldPos chain (POS_SET -> error -> adapter -> UART)");
    test_setpos_chain();
    itest::endCase();

    itest::beginCase("AUTOTUNE -> SETPOS E2E (+/-12 deg, fitted/measured plant)");
    test_autotune_setpos_e2e();
    itest::endCase();

    itest::beginCase("Large SETPOS moves (full-trajectory hard contract)");
    test_large_move();
    itest::endCase();

    const itest::Counters &c = itest::counters();
    std::cout << "=== integration summary: " << c.checks << " checks, "
              << c.failed << " failed ===\n";
    return c.failed == 0 ? 0 : 1;
}
