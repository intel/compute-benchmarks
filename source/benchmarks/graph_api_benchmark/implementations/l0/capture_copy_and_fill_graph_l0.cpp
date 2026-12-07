/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/test_case/register_test_case.h"

#include "definitions/capture_copy_and_fill_graph.h"

using namespace L0;

#ifdef WIN32

static TestResult run(const CaptureCopyAndFillGraphArguments &, Statistics &) {
    return TestResult::NoImplementation;
}

#else // WIN32

#include "framework/utility/timer.h"

#include <level_zero/zer_api.h>
#include <memory>
#include <sys/mman.h>

struct SystemMemoryUnmapper {
    size_t size;
    void operator()(void *pointer) const {
        munmap(pointer, this->size);
    }
};
using SystemMemory = std::unique_ptr<void, SystemMemoryUnmapper>;

static SystemMemory reserveSystemMemory(size_t size) {
    void *const pointer = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return SystemMemory(pointer == MAP_FAILED ? nullptr : pointer, SystemMemoryUnmapper{size});
}

static TestResult run(const CaptureCopyAndFillGraphArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    const size_t size = arguments.size;

    ExtensionProperties extensionProperties = ExtensionProperties::create()
                                                  .setGraphFunctions(true);
    LevelZero levelzero(QueueProperties::create().disable(), ContextProperties::create(), extensionProperties);

    if (!levelzero.isSharedSystemAllocSupported()) {
        return TestResult::DeviceNotCapable;
    }

    const SystemMemory source = reserveSystemMemory(size);
    const SystemMemory destination = reserveSystemMemory(size);
    if (source == nullptr || destination == nullptr) {
        return TestResult::Error;
    }
    constexpr uint8_t fillPattern = 0x5A;

    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &zeDefaultGPUImmediateCommandQueueDesc, &cmdList));

    Timer timer;
    for (auto i = 0u; i < arguments.iterations; i++) {
        ze_graph_handle_t graph{};
        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.graphCreate(levelzero.context, &graph, nullptr));

        timer.measureStart();
        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.commandListBeginCaptureIntoGraph(cmdList, graph, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(cmdList, destination.get(), source.get(), size, nullptr, 0, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryFill(cmdList, destination.get(), &fillPattern, sizeof(fillPattern), size, nullptr, 0, nullptr));
        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.commandListEndGraphCapture(cmdList, &graph, nullptr));
        timer.measureEnd();
        statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType(), "Capture");

        ze_executable_graph_handle_t execGraph{};
        timer.measureStart();
        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.commandListInstantiateGraph(graph, &execGraph, nullptr));
        timer.measureEnd();
        statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType(), "Finalize");

        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.executableGraphDestroy(execGraph));
        ASSERT_ZE_RESULT_SUCCESS(levelzero.graphExtension.graphDestroy(graph));
    }

    EXPECT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));

    return TestResult::Success;
}

#endif // WIN32

[[maybe_unused]] static RegisterTestCaseImplementation<CaptureCopyAndFillGraph> registerTestCase(run, Api::L0);
