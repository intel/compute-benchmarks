/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/buffer_contents_helper_l0.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/l0/utility/queue_families_helper.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/z_multi_queue_graph_submission.h"

#include <gtest/gtest.h>
#include <string>

using namespace L0;

namespace {

struct EngineTarget {
    ze_command_queue_desc_t desc{};
    std::string label{};
    bool isCopyEngine{};
};

struct GraphBranch {
    ze_command_list_handle_t list{};
    ze_event_handle_t joinEvent{};
    void *destination{};
};

struct ForkJoinGraph {
    ze_command_list_handle_t rootList{};
    ze_event_handle_t forkEvent{};
    std::vector<GraphBranch> branches{};
    ze_graph_handle_t graph{};
    ze_executable_graph_handle_t executableGraph{};
};

} // namespace

static TestResult run(const ZMultiQueueGraphSubmissionArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Gpu);
    const MeasurementFields cpuTypeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    // Probed before initializeExtension, which aborts on a missing entrypoint instead of skipping.
    LevelZero levelzero{QueueProperties::create().disable()};
    if (!levelzero.isExtensionSupported(ZE_RECORD_REPLAY_GRAPH_EXP_NAME)) {
        return TestResult::ApiNotCapable;
    }
    if (!levelzero.isCounterBasedEventsSupported()) {
        return TestResult::ApiNotCapable;
    }
    levelzero.initializeExtension(ExtensionProperties::create().setGraphFunctions(true));
    const auto &graphApi = levelzero.graphExtension;
    constexpr static auto copySize = 4096u;

    auto rootQueueDesc = QueueFamiliesHelper::getPropertiesForSelectingEngine(levelzero.device, Engine::Ccs0);
    if (rootQueueDesc == nullptr) {
        return TestResult::DeviceNotCapable;
    }
    rootQueueDesc->desc.flags = ZE_COMMAND_QUEUE_FLAG_IN_ORDER;

    std::vector<EngineTarget> engines{};
    for (const auto &selectedEngine : EngineBitmaskHelper::getSelectedEngines(arguments.ccsMask, arguments.bcsMask, arguments.useHpCopyEngine)) {
        const auto queueDesc = QueueFamiliesHelper::getPropertiesForSelectingEngine(levelzero.device, selectedEngine.engine);
        if (queueDesc == nullptr) {
            continue;
        }
        engines.push_back({queueDesc->desc, selectedEngine.label, selectedEngine.isCopyEngine});
        engines.back().desc.flags = ZE_COMMAND_QUEUE_FLAG_IN_ORDER;
        if (selectedEngine.isHighPriority) {
            engines.back().desc.priority = QueueProperties::create().setPriority(PriorityLevel::High).priority;
        }
    }
    if (engines.empty()) {
        return TestResult::DeviceNotCapable;
    }

    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    const auto kernelLoadResult = L0::KernelHelper::loadKernel(levelzero, "ulls_benchmark_empty_kernel.cl", "empty", &kernel, &module, nullptr);
    if (kernelLoadResult != TestResult::Success) {
        return kernelLoadResult;
    }
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernel, 1u, 1u, 1u));

    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    void *source{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &deviceAllocDesc, copySize, 0, levelzero.device, &source));
    ASSERT_ZE_RESULT_SUCCESS(BufferContentsHelperL0::fillBuffer(levelzero.device, levelzero.context, nullptr, rootQueueDesc->desc.ordinal,
                                                                source, copySize, BufferContents::Random, true));

    const size_t engineCount = engines.size();
    const size_t graphCount = arguments.graphCount;
    const ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    uint64_t *rootStartTimestamps{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocHost(levelzero.context, &hostAllocDesc, graphCount * sizeof(uint64_t), 0, reinterpret_cast<void **>(&rootStartTimestamps)));
    uint64_t *branchStartTimestamps{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocHost(levelzero.context, &hostAllocDesc, graphCount * engineCount * sizeof(uint64_t), 0, reinterpret_cast<void **>(&branchStartTimestamps)));

    const ze_event_counter_based_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_COUNTER_BASED_DESC, nullptr, ZE_EVENT_COUNTER_BASED_FLAG_IMMEDIATE,
                                                  ZE_EVENT_SCOPE_FLAG_DEVICE, ZE_EVENT_SCOPE_FLAG_DEVICE};
    const ze_group_count_t groupCount{1u, 1u, 1u};
    std::vector<ForkJoinGraph> graphs(graphCount);
    for (auto graphIndex = 0u; graphIndex < graphCount; graphIndex++) {
        auto &forkJoinGraph = graphs[graphIndex];
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &rootQueueDesc->desc, &forkJoinGraph.rootList));
        ASSERT_ZE_RESULT_SUCCESS(zeEventCounterBasedCreate(levelzero.context, levelzero.device, &eventDesc, &forkJoinGraph.forkEvent));

        std::vector<ze_event_handle_t> joinEvents{};
        forkJoinGraph.branches.resize(engineCount);
        for (auto engineIndex = 0u; engineIndex < engineCount; engineIndex++) {
            auto &branch = forkJoinGraph.branches[engineIndex];
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &engines[engineIndex].desc, &branch.list));
            ASSERT_ZE_RESULT_SUCCESS(zeEventCounterBasedCreate(levelzero.context, levelzero.device, &eventDesc, &branch.joinEvent));
            joinEvents.push_back(branch.joinEvent);
            if (engines[engineIndex].isCopyEngine) {
                ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &deviceAllocDesc, copySize, 0, levelzero.device, &branch.destination));
            }
        }

        ASSERT_ZE_RESULT_SUCCESS(graphApi.graphCreate(levelzero.context, &forkJoinGraph.graph, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(graphApi.commandListBeginCaptureIntoGraph(forkJoinGraph.rootList, forkJoinGraph.graph, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendWriteGlobalTimestamp(forkJoinGraph.rootList, &rootStartTimestamps[graphIndex], forkJoinGraph.forkEvent, 0, nullptr));
        for (auto engineIndex = 0u; engineIndex < engineCount; engineIndex++) {
            const auto &branch = forkJoinGraph.branches[engineIndex];
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendWriteGlobalTimestamp(branch.list, &branchStartTimestamps[graphIndex * engineCount + engineIndex], nullptr, 1, &forkJoinGraph.forkEvent));
            if (engines[engineIndex].isCopyEngine) {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(branch.list, branch.destination, source, copySize, branch.joinEvent, 0, nullptr));
            } else {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(branch.list, kernel, &groupCount, branch.joinEvent, 0, nullptr));
            }
        }
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendBarrier(forkJoinGraph.rootList, nullptr, static_cast<uint32_t>(joinEvents.size()), joinEvents.data()));
        ASSERT_ZE_RESULT_SUCCESS(graphApi.commandListEndGraphCapture(forkJoinGraph.rootList, &forkJoinGraph.graph, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(graphApi.commandListInstantiateGraph(forkJoinGraph.graph, &forkJoinGraph.executableGraph, nullptr));
    }

    const uint64_t timerResolution = levelzero.getTimerResolution(levelzero.device);
    const uint64_t timestampValidBitsMask = levelzero.getTimestampValidBitsMask(levelzero.device);
    const auto getElapsedTime = [&](const uint64_t startTimestamp, const uint64_t endTimestamp) {
        return levelzero.getAbsoluteTimestampTime(startTimestamp & timestampValidBitsMask, endTimestamp & timestampValidBitsMask,
                                                  timerResolution, timestampValidBitsMask);
    };

    Timer totalTimer;
    std::vector<Timer::Clock::duration> hostOffsets(graphCount);
    for (auto iteration = 0u; iteration < arguments.iterations; iteration++) {
        uint64_t hostEnqueueTimestamp{};
        uint64_t deviceEnqueueTimestamp{};
        ASSERT_ZE_RESULT_SUCCESS(zeDeviceGetGlobalTimestamps(levelzero.device, &hostEnqueueTimestamp, &deviceEnqueueTimestamp));
        const auto burstStart = Timer::Clock::now();
        totalTimer.measureStart();
        Timer::Clock::duration replayCallsTime{};
        for (auto graphIndex = 0u; graphIndex < graphCount; graphIndex++) {
            const auto replayStart = Timer::Clock::now();
            ASSERT_ZE_RESULT_SUCCESS(graphApi.commandListAppendGraph(graphs[graphIndex].rootList, graphs[graphIndex].executableGraph, nullptr, nullptr, 0, nullptr));
            const auto replayEnd = Timer::Clock::now();
            replayCallsTime += replayEnd - replayStart;
            hostOffsets[graphIndex] = replayStart - burstStart;
        }
        for (const auto &forkJoinGraph : graphs) {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(forkJoinGraph.rootList, std::numeric_limits<uint64_t>::max()));
        }
        totalTimer.measureEnd();

        auto lowestGraphLatency = std::chrono::nanoseconds::max();
        auto highestGraphLatency = std::chrono::nanoseconds::min();
        for (auto graphIndex = 0u; graphIndex < graphCount; graphIndex++) {
            const auto graphName = "Graph" + std::to_string(graphIndex);
            const auto hostOffset = std::chrono::duration_cast<std::chrono::nanoseconds>(hostOffsets[graphIndex]);
            const auto rootLatency = getElapsedTime(deviceEnqueueTimestamp, rootStartTimestamps[graphIndex]) - hostOffset;
            statistics.pushValue(rootLatency, typeSelector.getUnit(), typeSelector.getType(), graphName + " Root");
            auto graphLatency = rootLatency;
            for (auto engineIndex = 0u; engineIndex < engineCount; engineIndex++) {
                const auto branchStart = branchStartTimestamps[graphIndex * engineCount + engineIndex];
                const auto branchLatency = getElapsedTime(deviceEnqueueTimestamp, branchStart) - hostOffset;
                statistics.pushValue(branchLatency, typeSelector.getUnit(), typeSelector.getType(), graphName + " " + engines[engineIndex].label);
                statistics.pushValue(getElapsedTime(rootStartTimestamps[graphIndex], branchStart), typeSelector.getUnit(), typeSelector.getType(), graphName + " " + engines[engineIndex].label + " fork");
                graphLatency = std::max(graphLatency, branchLatency);
            }
            lowestGraphLatency = std::min(lowestGraphLatency, graphLatency);
            highestGraphLatency = std::max(highestGraphLatency, graphLatency);
        }
        statistics.pushValue(highestGraphLatency, typeSelector.getUnit(), typeSelector.getType(), "Max");
        if (graphCount > 1) {
            statistics.pushValue(highestGraphLatency - lowestGraphLatency, typeSelector.getUnit(), typeSelector.getType(), "Spread");
        }
        statistics.pushValue(replayCallsTime, cpuTypeSelector.getUnit(), cpuTypeSelector.getType(), "Submit (Cpu)");
        statistics.pushValue(totalTimer.get(), cpuTypeSelector.getUnit(), cpuTypeSelector.getType(), "Total (Cpu)");
    }

    for (const auto &forkJoinGraph : graphs) {
        ASSERT_ZE_RESULT_SUCCESS(graphApi.executableGraphDestroy(forkJoinGraph.executableGraph));
        ASSERT_ZE_RESULT_SUCCESS(graphApi.graphDestroy(forkJoinGraph.graph));
        for (const auto &branch : forkJoinGraph.branches) {
            if (branch.destination != nullptr) {
                ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, branch.destination));
            }
            ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(branch.joinEvent));
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(branch.list));
        }
        ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(forkJoinGraph.forkEvent));
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(forkJoinGraph.rootList));
    }
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, rootStartTimestamps));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, branchStartTimestamps));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, source));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
    ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));
    return TestResult::Success;
}

static RegisterTestCaseImplementation<ZMultiQueueGraphSubmission> registerTestCase(run, Api::L0, true);
