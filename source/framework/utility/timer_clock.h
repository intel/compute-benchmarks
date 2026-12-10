/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <chrono>

// The Windows OS clock (QueryPerformanceCounter) ticks at 10 MHz, which quantizes every CPU measurement to 100 ns.
// On Windows on x64 the invariant time stamp counter is read instead, scaled with a ratio calibrated against that clock.
class TimerClock {
  public:
    using duration = std::chrono::nanoseconds;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = std::chrono::time_point<TimerClock>;
    static constexpr bool is_steady = true;

    // Call once after the configuration is loaded, before the first measurement.
    static void initialize();
    static time_point now() noexcept;
};
