/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/utility/windows/timer_clock_windows.h"

#include "framework/configuration.h"
#include "framework/utility/cpu_topology.h"
#include "framework/utility/timer_clock.h"
#include "framework/utility/windows/windows.h"

#if defined(_M_X64)
#include <intrin.h>
#endif

namespace {
#if defined(_M_X64)
constexpr uint32_t maxExtendedLeafQuery = 0x80000000u;
constexpr uint32_t advancedPowerManagementLeaf = 0x80000007u;
constexpr uint32_t invariantTscBit = 1u << 8;
constexpr LONGLONG calibrationMilliseconds = 20;
constexpr LONGLONG millisecondsPerSecond = 1000;
constexpr double nanosecondsPerSecond = 1e9;
constexpr uint32_t anchorAttempts = 16;

struct TscConversion {
    bool enabled = false;
    uint64_t baseTicks = 0u;
    double nanosecondsPerTick = 0.0;
};

TscConversion tscConversion{};

bool hasInvariantTsc() {
    using CpuTopologyDetail::cpuidEx;
    if (cpuidEx(maxExtendedLeafQuery, 0u).eax < advancedPowerManagementLeaf) {
        return false;
    }
    return (cpuidEx(advancedPowerManagementLeaf, 0u).edx & invariantTscBit) != 0u;
}

struct Anchor {
    LONGLONG counter = 0;
    uint64_t ticks = 0;
};

// The narrowest of several TSC brackets around a counter read, so a thread switch cannot shift the anchor.
Anchor readAnchor() {
    Anchor best{};
    uint64_t bestWidth = UINT64_MAX;
    for (uint32_t attempt = 0; attempt < anchorAttempts; attempt++) {
        LARGE_INTEGER counter{};
        const uint64_t before = __rdtsc();
        QueryPerformanceCounter(&counter);
        const uint64_t after = __rdtsc();
        if (after - before < bestWidth) {
            bestWidth = after - before;
            best.counter = counter.QuadPart;
            best.ticks = before + (after - before) / 2;
        }
    }
    return best;
}

TscConversion calibrate() {
    TscConversion conversion{};
    if (Configuration::get().useOsTimer || !hasInvariantTsc()) {
        return conversion;
    }

    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    const LONGLONG calibrationCounts = frequency.QuadPart * calibrationMilliseconds / millisecondsPerSecond;

    const Anchor start = readAnchor();
    LARGE_INTEGER counter{};
    do {
        QueryPerformanceCounter(&counter);
    } while (counter.QuadPart - start.counter < calibrationCounts);
    const Anchor end = readAnchor();

    if (end.ticks <= start.ticks || end.counter <= start.counter) {
        return conversion;
    }

    const double elapsedNanoseconds = static_cast<double>(end.counter - start.counter) * nanosecondsPerSecond /
                                      static_cast<double>(frequency.QuadPart);
    conversion.enabled = true;
    conversion.baseTicks = start.ticks;
    conversion.nanosecondsPerTick = elapsedNanoseconds / static_cast<double>(end.ticks - start.ticks);
    return conversion;
}
#endif
} // namespace

void TimerClock::initialize() {
#if defined(_M_X64)
    tscConversion = calibrate();
#endif
}

TimerClock::time_point TimerClock::now() noexcept {
#if defined(_M_X64)
    if (tscConversion.enabled) {
        const uint64_t ticks = __rdtsc();
        // RDTSC is not serializing; without the fence the timed code can start before the counter is read.
        _mm_lfence();
        const auto elapsedTicks = static_cast<int64_t>(ticks - tscConversion.baseTicks);
        return time_point(duration(static_cast<rep>(static_cast<double>(elapsedTicks) * tscConversion.nanosecondsPerTick)));
    }
#endif
    return time_point(std::chrono::duration_cast<duration>(std::chrono::steady_clock::now().time_since_epoch()));
}

bool TimerClockWindows::isTscUsed() {
#if defined(_M_X64)
    return tscConversion.enabled;
#else
    return false;
#endif
}

std::chrono::nanoseconds TimerClockWindows::tscTicksToDuration(uint64_t ticks) {
#if defined(_M_X64)
    return std::chrono::nanoseconds(static_cast<std::chrono::nanoseconds::rep>(static_cast<double>(ticks) * tscConversion.nanosecondsPerTick));
#else
    static_cast<void>(ticks);
    return std::chrono::nanoseconds(0);
#endif
}
