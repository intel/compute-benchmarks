/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/argument/enum/engine_argument.h"
#include "framework/argument/long_hex_argument.h"
#include "framework/l0/levelzero.h"
#include "framework/l0/utility/buffer_contents_helper_l0.h"
#include "framework/l0/utility/queue_families_helper.h"
#include "framework/l0/utility/usm_helper.h"
#include "framework/utility/timer.h"
#include "framework/workload/workload.h"

#include <cstring>
#include <limits>
#include <vector>

struct P2pIpcCopyWorkloadArguments : WorkloadArgumentContainer {
    NonNegativeIntegerArgument deviceId;
    ByteSizeArgument size;
    EngineArgument engine;
    BooleanArgument useEvents;
    BooleanArgument writeToImport;
    LongHexArgument importIpcHandle;

    P2pIpcCopyWorkloadArguments()
        : deviceId(*this, "deviceId", "Root device that submits the copy and imports the buffer"),
          size(*this, "size", "Size of the copy"),
          engine(*this, "engine", "Engine of the submitting device"),
          useEvents(*this, "useEvents", "Report the GPU execution time of the copy instead of the CPU time"),
          writeToImport(*this, "writeToImport", "Copy from the local buffer to the imported buffer, otherwise from the imported buffer to the local buffer"),
          importIpcHandle(*this, "importIpcHandle", "Hex-encoded IPC handle of the buffer, acquired from zeMemGetIpcHandle") {}
};

struct P2pIpcCopyWorkload : Workload<P2pIpcCopyWorkloadArguments> {};

TestResult run(const P2pIpcCopyWorkloadArguments &arguments, Statistics &statistics, WorkloadSynchronization &synchronization, WorkloadIo &io) {
    L0::LevelZero levelzero(L0::QueueProperties::create().disable(), L0::ContextProperties::create());
    if (static_cast<size_t>(arguments.deviceId) >= levelzero.rootDevices.size()) {
        return TestResult::DeviceNotCapable;
    }
    const ze_device_handle_t device = levelzero.rootDevices[arguments.deviceId];
    const auto queueDesc = L0::QueueFamiliesHelper::getPropertiesForSelectingEngine(device, arguments.engine);
    if (queueDesc == nullptr) {
        return TestResult::DeviceNotCapable;
    }
    if (arguments.useEvents && !levelzero.isCounterBasedEventsSupported()) {
        return TestResult::ApiNotCapable;
    }
    ze_command_queue_desc_t commandQueueDesc = queueDesc->desc;
    commandQueueDesc.flags |= ZE_COMMAND_QUEUE_FLAG_IN_ORDER;

    const std::vector<uint8_t> &ipcHandleBytes = arguments.importIpcHandle;
    if (ipcHandleBytes.size() != ZE_MAX_IPC_HANDLE_SIZE) {
        return TestResult::InvalidArgs;
    }
    ze_ipc_mem_handle_t ipcHandle{};
    std::memcpy(ipcHandle.data, ipcHandleBytes.data(), ZE_MAX_IPC_HANDLE_SIZE);
    void *importedBuffer{};
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeMemOpenIpcHandle(levelzero.context, device, ipcHandle, 0, &importedBuffer));

    void *localBuffer{};
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(L0::UsmHelper::allocate(UsmRuntimeMemoryPlacement::Device, levelzero, device, arguments.size, &localBuffer));
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(BufferContentsHelperL0::fillBuffer(device, levelzero.context, nullptr, 0, localBuffer, arguments.size, BufferContents::Random, true));
    void *destination = arguments.writeToImport ? importedBuffer : localBuffer;
    const void *source = arguments.writeToImport ? localBuffer : importedBuffer;

    ze_event_handle_t event{};
    if (arguments.useEvents) {
        ze_event_counter_based_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_COUNTER_BASED_DESC};
        eventDesc.flags = ZE_EVENT_COUNTER_BASED_FLAG_IMMEDIATE | ZE_EVENT_COUNTER_BASED_FLAG_HOST_VISIBLE | ZE_EVENT_COUNTER_BASED_FLAG_DEVICE_TIMESTAMP;
        eventDesc.signal = ZE_EVENT_SCOPE_FLAG_HOST;
        eventDesc.wait = ZE_EVENT_SCOPE_FLAG_HOST;
        ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeEventCounterBasedCreate(levelzero.context, device, &eventDesc, &event));
    }
    ze_command_list_handle_t cmdList{};
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeCommandListCreateImmediate(levelzero.context, device, &commandQueueDesc, &cmdList));

    Timer timer{};
    for (auto i = 0u; i < arguments.iterations; i++) {
        synchronization.synchronize(io);
        timer.measureStart();
        ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeCommandListAppendMemoryCopy(cmdList, destination, source, arguments.size, event, 0, nullptr));
        ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
        timer.measureEnd();
        std::chrono::nanoseconds copyTime = timer.get();
        if (arguments.useEvents) {
            ze_kernel_timestamp_result_t timestamp{};
            ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeEventQueryKernelTimestamp(event, &timestamp));
            copyTime = levelzero.getAbsoluteKernelExecutionTime(timestamp.global, device);
        }
        statistics.pushValue(copyTime, MeasurementUnit::Unknown, MeasurementType::Unknown);
    }

    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeCommandListDestroy(cmdList));
    if (event != nullptr) {
        ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeEventDestroy(event));
    }
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeMemFree(levelzero.context, localBuffer));
    ZE_RESULT_SUCCESS_OR_RETURN_ERROR(zeMemCloseIpcHandle(levelzero.context, importedBuffer));
    return TestResult::Success;
}

int main(int argc, char **argv) {
    P2pIpcCopyWorkload workload;
    P2pIpcCopyWorkload::implementation = run;
    return workload.runFromCommandLine(argc, argv);
}
