/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/test_case/register_test_case.h"

#include "definitions/reduction5.h"

#include <level_zero/zer_api.h>
#include <limits>

using namespace L0;

static TestResult run(const ReductionArguments5 &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Gpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero{};

    const size_t sizeInBytes = (arguments.numberOfElements + 1) * sizeof(int32_t);
    if (sizeInBytes > levelzero.getDeviceProperties().maxMemAllocSize) {
        return TestResult::DeviceNotCapable;
    }

    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    if (auto result = KernelHelper::loadKernel(levelzero, "miscellaneous_benchmark_reduction5.cl", "reduction", &kernel, &module, nullptr); result != TestResult::Success) {
        return result;
    }

    auto data = std::make_unique<int32_t[]>(arguments.numberOfElements + 1);
    int32_t expectedSum = 0;
    int32_t value = 0;
    for (auto i = 0u; i < arguments.numberOfElements; i++) {
        value++;
        if (value > 4) {
            value = 0;
        }
        data[i] = value;
        expectedSum += value;
    }
    data[arguments.numberOfElements] = 0;

    void *buffer{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, sizeInBytes, 0, levelzero.device, &buffer));
    int32_t *const sumLocation = static_cast<int32_t *>(buffer) + arguments.numberOfElements;

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP | ZE_EVENT_POOL_FLAG_HOST_VISIBLE, 1};
    ze_event_pool_handle_t eventPool{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 1, &levelzero.device, &eventPool));
    ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, 0, ZE_EVENT_SCOPE_FLAG_HOST, ZE_EVENT_SCOPE_FLAG_HOST};
    ze_event_handle_t profilingEvent{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &profilingEvent));

    const uint32_t elementsPerWorkItem = 2u;
    const uint32_t groupSize = 512u;
    const auto globalSize = static_cast<uint32_t>(arguments.numberOfElements / elementsPerWorkItem);
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, groupSize, 1u, 1u));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 0, sizeof(buffer), &buffer));
    const ze_group_count_t groupCount{globalSize / groupSize, 1u, 1u};

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, buffer, data.get(), sizeInBytes, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, nullptr, 0, nullptr));
    int32_t actualSum{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, &actualSum, sumLocation, sizeof(actualSum), nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
    const auto testResult = (actualSum == expectedSum) ? TestResult::Success : TestResult::VerificationFail;

    if (testResult == TestResult::Success) {
        const int32_t zero = 0;
        for (auto i = 0u; i < arguments.iterations; i++) {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, sumLocation, &zero, sizeof(zero), nullptr, 0, nullptr));
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, profilingEvent, 0, nullptr));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostSynchronize(profilingEvent, std::numeric_limits<uint64_t>::max()));
            ze_kernel_timestamp_result_t timestampResult{};
            ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(profilingEvent, &timestampResult));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(profilingEvent));
            const auto kernelTime = levelzero.getAbsoluteKernelExecutionTime(timestampResult.global);
            statistics.pushValue(kernelTime, typeSelector.getUnit(), typeSelector.getType(), "time");
            statistics.pushValue(kernelTime, sizeInBytes, MeasurementUnit::GigabytesPerSecond, typeSelector.getType(), "bw");
        }
    }

    ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(profilingEvent));
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, buffer));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));

    return testResult;
}

static RegisterTestCaseImplementation<Reduction5> registerTestCase(run, Api::L0);
