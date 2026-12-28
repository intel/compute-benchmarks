/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/aligned_allocator.h"
#include "framework/utility/timer.h"

#include "definitions/append_mem_copy_batched.h"

#include <cstring>
#include <memory>
#include <vector>

using namespace L0;

static TestResult run(const AppendMemCopyBatchedArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero;
    if (!levelzero.isCounterBasedEventsSupported()) {
        return TestResult::ApiNotCapable;
    }
    Timer timer;

    const size_t bufferSize = arguments.size;
    const uint32_t appendCount = arguments.appendCount;

    void *deviceBuffer = nullptr;
    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &deviceAllocDesc, bufferSize, 0, levelzero.device, &deviceBuffer));

    using HostBuffer = std::unique_ptr<void, decltype(&Allocator::alignedFree)>;
    std::vector<HostBuffer> hostBuffers;
    hostBuffers.reserve(appendCount);
    for (auto j = 0u; j < appendCount; ++j) {
        hostBuffers.emplace_back(Allocator::alloc4KBAligned(bufferSize), &Allocator::alignedFree);
        std::memset(hostBuffers.back().get(), 0, bufferSize);
    }

    ze_event_counter_based_desc_t eventDesc = defaultIntelCounterBasedEventDesc;
    eventDesc.flags = ZE_EVENT_COUNTER_BASED_FLAG_IMMEDIATE;
    if (arguments.useProfiling) {
        eventDesc.flags |= ZE_EVENT_COUNTER_BASED_FLAG_DEVICE_TIMESTAMP;
    }
    ze_event_handle_t event = nullptr;
    ASSERT_ZE_RESULT_SUCCESS(zeEventCounterBasedCreate(levelzero.context, levelzero.device, &eventDesc, &event));

    ze_command_queue_desc_t commandQueueDesc = levelzero.commandQueueDesc;
    commandQueueDesc.flags |= ZE_COMMAND_QUEUE_FLAG_IN_ORDER;
    ze_command_list_handle_t cmdList = nullptr;
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &commandQueueDesc, &cmdList));

    const bool toDevice = arguments.direction == CopyDirection::HostToDevice;
    for (auto i = 0u; i < arguments.iterations; i++) {
        timer.measureStart();
        for (auto j = 0u; j < appendCount; ++j) {
            void *hostBuffer = hostBuffers[j].get();
            void *dst = toDevice ? deviceBuffer : hostBuffer;
            const void *src = toDevice ? hostBuffer : deviceBuffer;
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, dst, src, bufferSize, event, 0, nullptr));
        }
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
        timer.measureEnd();

        statistics.pushFractionalValue(Statistics::FractionalDuration(timer.get()) / appendCount, typeSelector.getUnit(), typeSelector.getType());
    }

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(event));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, deviceBuffer));

    return TestResult::Success;
}

static RegisterTestCaseImplementation<AppendMemCopyBatched> registerTestCase(run, Api::L0);
