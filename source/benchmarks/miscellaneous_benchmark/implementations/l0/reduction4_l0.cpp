/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/test_case/register_test_case.h"

#include "definitions/reduction4.h"

#include <level_zero/zer_api.h>
#include <limits>

using namespace L0;

static TestResult run(const ReductionArguments4 &arguments, Statistics &statistics) {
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
    if (auto result = KernelHelper::loadModule(levelzero, "miscellaneous_benchmark_reduction4.cl", &module, nullptr); result != TestResult::Success) {
        return result;
    }
    ze_kernel_handle_t kernel{};
    ze_kernel_desc_t kernelDesc{ZE_STRUCTURE_TYPE_KERNEL_DESC};
    kernelDesc.pKernelName = "reduction";
    ASSERT_ZE_RESULT_SUCCESS(zeKernelCreate(module, &kernelDesc, &kernel));
    ze_kernel_handle_t finalKernel{};
    ze_kernel_desc_t finalKernelDesc{ZE_STRUCTURE_TYPE_KERNEL_DESC};
    finalKernelDesc.pKernelName = "reduction2";
    ASSERT_ZE_RESULT_SUCCESS(zeKernelCreate(module, &finalKernelDesc, &finalKernel));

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

    const auto globalSize = static_cast<uint32_t>(arguments.numberOfElements / sizeof(int32_t));
    const uint32_t groupSize = 256u;
    const uint32_t partialSumCount = globalSize / groupSize;

    void *buffer{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, sizeInBytes, 0, levelzero.device, &buffer));
    void *partialSums{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, partialSumCount * sizeof(int32_t), 0, levelzero.device, &partialSums));

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP | ZE_EVENT_POOL_FLAG_HOST_VISIBLE, 1};
    ze_event_pool_handle_t eventPool{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 1, &levelzero.device, &eventPool));
    ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, 0, ZE_EVENT_SCOPE_FLAG_HOST, ZE_EVENT_SCOPE_FLAG_HOST};
    ze_event_handle_t profilingEvent{};
    ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &profilingEvent));

    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, groupSize, 1u, 1u));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 0, sizeof(buffer), &buffer));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 1, sizeof(partialSums), &partialSums));
    const ze_group_count_t groupCount{partialSumCount, 1u, 1u};

    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(finalKernel, 1u, 1u, 1u));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(finalKernel, 0, sizeof(buffer), &buffer));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(finalKernel, 1, sizeof(partialSums), &partialSums));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(finalKernel, 2, sizeof(partialSumCount), &partialSumCount));
    const ze_group_count_t finalGroupCount{1u, 1u, 1u};

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, buffer, data.get(), sizeInBytes, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, finalKernel, &finalGroupCount, nullptr, 0, nullptr));
    int32_t actualSum{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, &actualSum, partialSums, sizeof(actualSum), nullptr, 0, nullptr));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
    const auto testResult = (actualSum == expectedSum) ? TestResult::Success : TestResult::VerificationFail;

    if (testResult == TestResult::Success) {
        for (auto i = 0u; i < arguments.iterations; i++) {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, profilingEvent, 0, nullptr));
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, finalKernel, &finalGroupCount, nullptr, 0, nullptr));
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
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
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, partialSums));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(finalKernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));

    return testResult;
}

static RegisterTestCaseImplementation<Reduction4> registerTestCase(run, Api::L0);
