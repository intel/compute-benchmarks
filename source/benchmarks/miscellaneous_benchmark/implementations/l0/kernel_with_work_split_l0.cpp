/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/kernel_with_work_split.h"

#include <level_zero/zer_api.h>
#include <limits>

using namespace L0;

static TestResult run(const KernelWithWorkArgumentsSplit &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, arguments.useEvents ? MeasurementType::Gpu : MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero{};
    if (!levelzero.isExtensionSupported(ZE_GLOBAL_OFFSET_EXP_NAME)) {
        return TestResult::DriverFunctionNotFound;
    }
    Timer timer{};

    const auto splitCount = static_cast<uint32_t>(arguments.splitSize);
    const auto workgroupSize = static_cast<uint32_t>(arguments.workgroupSize);
    const auto workgroupsInOneSplit = static_cast<uint32_t>(arguments.workgroupCount / arguments.splitSize);

    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    if (auto result = KernelHelper::loadKernel(levelzero, selectKernel(arguments.usedIds, "cl"), "write_one", &kernel, &module, nullptr); result != TestResult::Success) {
        return result;
    }

    const auto bufferSize = sizeof(int32_t) * arguments.workgroupCount * arguments.workgroupSize;
    void *buffer{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &zeDefaultGPUDeviceMemAllocDesc, bufferSize, 0, levelzero.device, &buffer));

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP | ZE_EVENT_POOL_FLAG_HOST_VISIBLE, splitCount};
    ze_event_pool_handle_t eventPool{};
    std::vector<ze_event_handle_t> profilingEvents(splitCount);
    if (arguments.useEvents) {
        ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 1, &levelzero.device, &eventPool));
        for (auto splitId = 0u; splitId < splitCount; splitId++) {
            ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, splitId, ZE_EVENT_SCOPE_FLAG_HOST, ZE_EVENT_SCOPE_FLAG_HOST};
            ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &profilingEvents[splitId]));
        }
    }

    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, workgroupSize, 1u, 1u));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernel, 0, sizeof(buffer), &buffer));
    const ze_group_count_t groupCount{workgroupsInOneSplit, 1u, 1u};

    for (auto i = 0u; i < arguments.iterations; i++) {
        timer.measureStart();
        for (auto splitId = 0u; splitId < splitCount; splitId++) {
            ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGlobalOffsetExp(kernel, splitId * workgroupSize * workgroupsInOneSplit, 0u, 0u));
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(cmdList, kernel, &groupCount, arguments.useEvents ? profilingEvents[splitId] : nullptr, 0, nullptr));
        }
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
        timer.measureEnd();

        if (arguments.useEvents) {
            ze_kernel_timestamp_result_t firstTimestamp{};
            ze_kernel_timestamp_result_t lastTimestamp{};
            ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(profilingEvents.front(), &firstTimestamp));
            ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(profilingEvents.back(), &lastTimestamp));
            for (auto &event : profilingEvents) {
                ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(event));
            }
            const ze_kernel_timestamp_data_t allSplits{firstTimestamp.global.kernelStart, lastTimestamp.global.kernelEnd};
            statistics.pushValue(levelzero.getAbsoluteKernelExecutionTime(allSplits), typeSelector.getUnit(), typeSelector.getType());
        } else {
            statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType());
        }
    }

    if (arguments.useEvents) {
        for (auto &event : profilingEvents) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(event));
        }
        ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    }
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, buffer));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));

    return TestResult::Success;
}

static RegisterTestCaseImplementation<KernelWithWorkSplit> registerTestCase(run, Api::L0);
