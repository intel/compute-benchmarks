/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/batched_measurement.h"
#include "framework/utility/timer.h"

#include "definitions/driver_get.h"

#include <gtest/gtest.h>

using namespace L0;

static TestResult run(const DriverGetArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    QueueProperties queueProperties = QueueProperties::create().disable();
    LevelZero levelzero(queueProperties);
    Timer timer;

    uint32_t driverCount = 0;
    for (auto j = 0u; j < arguments.iterations; j++) {
        if (arguments.getDriverCount) {
            const auto getCount = [&]() {
                driverCount = 0;
                ASSERT_ZE_RESULT_SUCCESS(zeDriverGet(&driverCount, nullptr));
                return TestResult::Success;
            };
            ASSERT_TEST_RESULT_SUCCESS(measureBatched(timer, statistics, typeSelector, arguments.callsPerSample, getCount));
        } else {
            ASSERT_ZE_RESULT_SUCCESS(zeDriverGet(&driverCount, nullptr));
            EXPECT_NE(0u, driverCount);
            std::vector<ze_driver_handle_t> drivers(driverCount);
            const auto getHandles = [&]() {
                ASSERT_ZE_RESULT_SUCCESS(zeDriverGet(&driverCount, drivers.data()));
                return TestResult::Success;
            };
            ASSERT_TEST_RESULT_SUCCESS(measureBatched(timer, statistics, typeSelector, arguments.callsPerSample, getHandles));
        }

        driverCount = 0;
    }
    return TestResult::Success;
}

static RegisterTestCaseImplementation<DriverGet> registerTestCase(run, Api::L0);
