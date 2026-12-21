/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/batched_measurement.h"
#include "framework/utility/file_helper.h"
#include "framework/utility/timer.h"

#include "definitions/event_query_status.h"

#include <gtest/gtest.h>

using namespace L0;

static TestResult run(const EventQueryStatusArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero;
    Timer timer;

    ze_event_pool_desc_t eventPoolDesc = {ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, 0, 2u};
    auto eventPoolFlags = ZE_EVENT_POOL_FLAG_HOST_VISIBLE;
    eventPoolDesc.flags = eventPoolFlags;

    ze_event_pool_handle_t eventPool{};
    ze_event_handle_t event{};

    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 0, nullptr, &eventPool));

    ze_event_desc_t eventDesc = {ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, 0, 0, 0};
    eventDesc.signal = ZE_EVENT_SCOPE_FLAG_HOST;
    eventDesc.wait = ZE_EVENT_SCOPE_FLAG_DEVICE;
    ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &event));

    if (arguments.eventSignaled) {
        ASSERT_ZE_RESULT_SUCCESS(zeEventHostSignal(event));
    }

    const size_t callsPerSample = arguments.eventSignaled ? arguments.callsPerSample : 1u;
    const auto queryStatus = [&]() {
        zeEventQueryStatus(event);
        return TestResult::Success;
    };
    for (auto i = 0u; i < arguments.iterations; i++) {
        ASSERT_TEST_RESULT_SUCCESS(measureBatched(timer, statistics, typeSelector, callsPerSample, queryStatus));
    }

    ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(event));
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    return TestResult::Success;
}

static RegisterTestCaseImplementation<EventQueryStatus> registerTestCase(run, Api::L0);
