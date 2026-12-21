/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <chrono>
#include <cstddef>

class TimerWindowLog {
  public:
    static void record(std::chrono::nanoseconds window);
    static void clear();
    static size_t getCount();
    static std::chrono::nanoseconds getMedian();
};
