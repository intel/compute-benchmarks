/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <cstddef>

namespace KernelArgConstants {
// Nominal number of eat_time kernel operations per requested microsecond.
// It is not a measured rate: the real kernel time depends on the platform
// and the GPU frequency.
constexpr inline size_t eatTimeCount = 4u;
} // namespace KernelArgConstants
