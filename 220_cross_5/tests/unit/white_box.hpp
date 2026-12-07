#ifndef GOEN220_TESTS_UNIT_WHITE_BOX_HPP
#define GOEN220_TESTS_UNIT_WHITE_BOX_HPP

// ─────────────────────────────────────────────────────────────────────────────
//  Test-only access layer.
//
//  All sources of the tracking loop are compiled AS-IS (the real .cpp files are
//  pulled in by white_box_pid.cpp / white_box_adapter.cpp).  The only trick
//  here is that the test build sees the classes with `private` mapped to
//  `public`, so the tests can assert on the exact internal state and call the
//  private helpers named in the task:
//      TrackerAdapter::calcAngles()
//      TrackerAdapter::interpolateAndpreparePIDKoefs()
//      TrackerAdapter::setCurTrackerFrameDist()
//
//  Standard library headers are pulled in BEFORE the macro is defined; after
//  that macro is undefined again.  Every TU of this test executable includes
//  this header, so all TUs share one identical class definition.
// ─────────────────────────────────────────────────────────────────────────────

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <math.h>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <stdint.h>

#define private public
#include "pid_regulator.hpp"
#include "slewRatelimiter.hpp"
#include "simple_exponential_filter.hpp"
#include "vdb_vrt_tracker_adapter_impl.hpp"
#undef private

#endif // GOEN220_TESTS_UNIT_WHITE_BOX_HPP
