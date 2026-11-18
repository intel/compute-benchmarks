/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/test_case/register_test_case.h"

#include "definitions/ioq_kernel_switch_latency.h"

#include <level_zero/zer_api.h>
#include <limits>

using namespace L0;

static TestResult run(const IoqKernelSwitchLatencyArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Gpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero{};

    const auto kernelCount = static_cast<uint32_t>(arguments.kernelCount);
    const uint32_t globalSize = 64 * 1024u;
    const uint32_t groupSize = 64u;

    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    if (auto result = KernelHelper::loadKernel(levelzero, "benchmark_write_multiple.cl", "write_multiple", &kernel, &module, nullptr); result != TestResult::Success) {
        return result;
    }

    const auto bufferSize = sizeof(int32_t) * globalSize;
    void *buffer{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, bufferSize, 0, levelzero.device, &buffer));

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP | ZE_EVENT_POOL_FLAG_HOST_VISIBLE, kernelCount};
    ze_event_pool_handle_t eventPool{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 1, &levelzero.device, &eventPool));
    std::vector<ze_event_handle_t> profilingEvents(kernelCount);
    for (auto j = 0u; j < kernelCount; j++) {
        ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, j, ZE_EVENT_SCOPE_FLAG_HOST, ZE_EVENT_SCOPE_FLAG_HOST};
        ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &profilingEvents[j]));
    }

    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, groupSize, 1u, 1u));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 0, sizeof(buffer), &buffer));
    const ze_group_count_t groupCount{globalSize / groupSize, 1u, 1u};

    auto testResult = TestResult::Success;
    std::vector<ze_kernel_timestamp_result_t> timestamps(kernelCount);
    for (auto i = 0u; i < arguments.iterations; ++i) {
        for (auto j = 0u; j < kernelCount; ++j) {
            if (arguments.useEvents && j >= 1) {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, profilingEvents[j], 1, &profilingEvents[j - 1]));
            } else {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, profilingEvents[j], 0, nullptr));
            }
        }
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));

        for (auto j = 0u; j < kernelCount; ++j) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(profilingEvents[j], &timestamps[j]));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(profilingEvents[j]));
        }

        auto switchTime = std::chrono::nanoseconds(0u);
        size_t validSwitchTimeValueCount = 0u;
        for (auto j = 1u; j < kernelCount; ++j) {
            const auto previousKernelEnd = timestamps[j - 1].global.kernelEnd;
            const auto kernelStart = timestamps[j].global.kernelStart;
            if (kernelStart >= previousKernelEnd) {
                switchTime += levelzero.getAbsoluteKernelExecutionTime(ze_kernel_timestamp_data_t{previousKernelEnd, kernelStart});
                ++validSwitchTimeValueCount;
            }
        }

        if (validSwitchTimeValueCount == 0u) {
            testResult = TestResult::Error;
            break;
        }

        statistics.pushValue(switchTime / validSwitchTimeValueCount, typeSelector.getUnit(), typeSelector.getType());
    }

    for (auto &event : profilingEvents) {
        ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(event));
    }
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, buffer));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));

    return testResult;
}

static RegisterTestCaseImplementation<IoqKernelSwitchLatency> registerTestCase(run, Api::L0);
