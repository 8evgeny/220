#ifndef GOEN220_SERVICE_SELFTEST_H
#define GOEN220_SERVICE_SELFTEST_H

// ═══════════════════════════════════════════════════════════════════════
//  Service-side DIAGNOSTIC self-checks for the trapezoid / ControlTracking
//  path. These bridge the gap between Software/tests/unit/test_trapezoid.cpp
//  (12 invariants) and the running daemon.
//
//  IMPORTANT: these are PURE LOCAL COMPUTATIONS. They touch no GSP host,
//  no UART, no control state and no worker threads, so they cannot change
//  production control behaviour. Results are logged via qInfo() with the
//  `[SELFTEST trap]` / `[SELFTEST mode]` prefixes.
//
//  The GSP command/protocol headers live in the Goen220GyroPlatformHost
//  library's PRIVATE include tree (only include/ is exported), so linking
//  SetControlTrackingCommand from the app target is not possible. The mode
//  check therefore uses a byte-level serializer that mirrors the wire layout
//  of GyroPlatformProtocol.h + VdbProtocol.h +
//  DelimiterAndCrc8CommandDecorator exactly.
//
//  Set GOEN_TRACE_PATH=1 in the environment to append numeric/wire detail to
//  each PASS/FAIL line; the verdict lines themselves are always logged.
// ═══════════════════════════════════════════════════════════════════════

namespace goen220 {

// Runs the 12 local trapezoid reference-model invariants.
// Returns the number of FAILED checks (0 == all PASS).
int runTrapezoidSelftest();

// Serializes a ControlTracking command at byte level, decodes it back and
// checks func==0x04 plus round-trip of the 4 payload floats.
// Returns the number of FAILED checks (0 == all PASS).
int runModeSelftest();

} // namespace goen220

#endif // GOEN220_SERVICE_SELFTEST_H
