/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/utility/timer_window_log.h"

#include <algorithm>
#include <mutex>
#include <vector>

namespace {
std::mutex mutex;
std::vector<std::chrono::nanoseconds> windows;
} // namespace

void TimerWindowLog::record(std::chrono::nanoseconds window) {
    const std::lock_guard<std::mutex> lock(mutex);
    windows.push_back(window);
}

void TimerWindowLog::clear() {
    const std::lock_guard<std::mutex> lock(mutex);
    windows.clear();
}

size_t TimerWindowLog::getCount() {
    const std::lock_guard<std::mutex> lock(mutex);
    return windows.size();
}

std::chrono::nanoseconds TimerWindowLog::getMedian() {
    const std::lock_guard<std::mutex> lock(mutex);
    if (windows.empty()) {
        return std::chrono::nanoseconds(0);
    }
    std::vector<std::chrono::nanoseconds> sorted = windows;
    const auto middle = sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2);
    std::nth_element(sorted.begin(), middle, sorted.end());
    return *middle;
}
