/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/test_case/register_test_case.h"

#include "definitions/matrix_multiply.h"

#include <cstring>
#include <level_zero/zer_api.h>
#include <limits>

using namespace L0;

static TestResult run(const MatrixMultiplyArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::GigabytesPerSecond, MeasurementType::Gpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero{};

    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    if (auto result = KernelHelper::loadKernel(levelzero, "miscellaneous_benchmark_vector_sum.cl", "sum", &kernel, &module, nullptr); result != TestResult::Success) {
        return result;
    }

    const size_t sizeInElements = arguments.numberOfElementsX * arguments.numberOfElementsY * arguments.numberOfElementsZ;
    const size_t sizeInBytes = sizeInElements * sizeof(int);

    auto dataX = std::make_unique<int[]>(sizeInElements);
    auto dataY = std::make_unique<int[]>(sizeInElements);
    auto results = std::make_unique<int[]>(sizeInElements);

    const uint32_t gws[] = {static_cast<uint32_t>(arguments.numberOfElementsX), static_cast<uint32_t>(arguments.numberOfElementsY), static_cast<uint32_t>(arguments.numberOfElementsZ)};

    int counter = 0;
    for (auto z = 0u; z < gws[2]; z++) {
        for (auto y = 0u; y < gws[1]; y++) {
            for (auto x = 0u; x < gws[0]; x++) {
                const auto index = x + y * gws[0] + z * gws[0] * gws[1];
                dataX[index] = counter++;
                dataY[index] = counter++;
                results[index] = dataX[index] + dataY[index];
            }
        }
    }

    void *bufferX{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, sizeInBytes, 0, levelzero.device, &bufferX));
    void *bufferY{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, sizeInBytes, 0, levelzero.device, &bufferY));
    void *bufferResults{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, sizeInBytes, 0, levelzero.device, &bufferResults));

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP | ZE_EVENT_POOL_FLAG_HOST_VISIBLE, 1};
    ze_event_pool_handle_t eventPool{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 1, &levelzero.device, &eventPool));
    ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, 0, ZE_EVENT_SCOPE_FLAG_HOST, ZE_EVENT_SCOPE_FLAG_HOST};
    ze_event_handle_t profilingEvent{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &profilingEvent));

    uint32_t groupSize[3] = {};
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSuggestGroupSize(kernel, gws[0], gws[1], gws[2], &groupSize[0], &groupSize[1], &groupSize[2]));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, groupSize[0], groupSize[1], groupSize[2]));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 0, sizeof(bufferResults), &bufferResults));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 1, sizeof(bufferX), &bufferX));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 2, sizeof(bufferY), &bufferY));
    const ze_group_count_t groupCount{gws[0] / groupSize[0], gws[1] / groupSize[1], gws[2] / groupSize[2]};

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, bufferX, dataX.get(), sizeInBytes, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, bufferY, dataY.get(), sizeInBytes, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, nullptr, 0, nullptr));
    auto resultsFromRun = std::make_unique<int[]>(sizeInElements);
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, resultsFromRun.get(), bufferResults, sizeInBytes, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
    const auto testResult = (memcmp(resultsFromRun.get(), results.get(), sizeInBytes) == 0) ? TestResult::Success : TestResult::VerificationFail;

    if (testResult == TestResult::Success) {
        for (auto i = 0u; i < arguments.iterations; i++) {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, profilingEvent, 0, nullptr));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostSynchronize(profilingEvent, std::numeric_limits<uint64_t>::max()));
            ze_kernel_timestamp_result_t timestampResult{};
            ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(profilingEvent, &timestampResult));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(profilingEvent));
            statistics.pushValue(levelzero.getAbsoluteKernelExecutionTime(timestampResult.global), sizeInBytes * 3, typeSelector.getUnit(), typeSelector.getType(), "bw");
        }
    }

    ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(profilingEvent));
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, bufferX));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, bufferY));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, bufferResults));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));

    return testResult;
}

static RegisterTestCaseImplementation<MatrixMultiply> registerTestCase(run, Api::L0);
