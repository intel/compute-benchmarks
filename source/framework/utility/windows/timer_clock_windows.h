/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <chrono>
#include <cstdint>

namespace TimerClockWindows {
// True when TimerClock reads the time stamp counter, i.e. after TimerClock::initialize() calibrated it.
bool isTscUsed();

// Converts time stamp counter ticks with the ratio TimerClock calibrated. Only valid when isTscUsed().
std::chrono::nanoseconds tscTicksToDuration(uint64_t ticks);
} // namespace TimerClockWindows
