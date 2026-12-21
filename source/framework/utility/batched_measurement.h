/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/test_case/test_result.h"
#include "framework/utility/error.h"
#include "framework/utility/statistics.h"
#include "framework/utility/timer.h"

#include <cstddef>

template <typename Call>
TestResult measureBatched(Timer &timer, Statistics &statistics, const MeasurementFields &typeSelector, size_t callsPerSample, const Call &call) {
    FATAL_ERROR_IF(callsPerSample == 0, "measureBatched needs at least one call per sample");

    timer.measureStart();
    // A count-up loop over a run-time count compiled to an extra load and compare per call, which added a few ns to the measured time of one call.
    for (size_t remainingCalls = callsPerSample; remainingCalls > 0; remainingCalls--) {
        ASSERT_TEST_RESULT_SUCCESS(call());
    }
    timer.measureEnd();

    statistics.pushFractionalValue(Statistics::FractionalDuration(timer.get()) / callsPerSample, typeSelector.getUnit(), typeSelector.getType());
    return TestResult::Success;
}
