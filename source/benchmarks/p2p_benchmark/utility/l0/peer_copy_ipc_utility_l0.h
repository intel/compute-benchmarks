/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/enum/engine.h"
#include "framework/l0/levelzero.h"
#include "framework/l0/utility/buffer_contents_helper_l0.h"
#include "framework/l0/utility/usm_helper.h"
#include "framework/test_case/test_result.h"
#include "framework/utility/hex_helper.h"
#include "framework/utility/process_group.h"
#include "framework/utility/statistics.h"

#include "definitions/peer_copy_arguments.h"
#include "utility/l0/peer_copy_utility_l0.h"

#include <cstring>
#include <string>

inline TestResult measurePeerCopyIpc(const PeerCopyArguments &arguments, Engine engine, PeerCopyDirection direction, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::GigabytesPerSecond, arguments.useEvents ? MeasurementType::Gpu : MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    L0::LevelZero levelzero(L0::QueueProperties::create().disable(), L0::ContextProperties::create());
    if ((levelzero.getIpcProperties().flags & ZE_IPC_PROPERTY_FLAG_MEMORY) == 0) {
        return TestResult::DeviceNotCapable;
    }
    const size_t deviceCount = levelzero.rootDevices.size();
    if (static_cast<size_t>(arguments.localDeviceId) >= deviceCount || static_cast<size_t>(arguments.peerDeviceId) >= deviceCount) {
        return TestResult::DeviceNotCapable;
    }
    const ze_device_handle_t localDevice = levelzero.rootDevices[arguments.localDeviceId];
    const ze_device_handle_t peerDevice = levelzero.rootDevices[arguments.peerDeviceId];
    ze_bool_t canAccessPeer = false;
    ASSERT_ZE_RESULT_SUCCESS(zeDeviceCanAccessPeer(localDevice, peerDevice, &canAccessPeer));
    if (!canAccessPeer) {
        return TestResult::DeviceNotCapable;
    }

    const size_t copySize = arguments.size;
    void *peerBuffer{};
    ASSERT_ZE_RESULT_SUCCESS(L0::UsmHelper::allocateIpcExportable(UsmMemoryPlacement::Device, levelzero, peerDevice, copySize, &peerBuffer));
    ASSERT_ZE_RESULT_SUCCESS(BufferContentsHelperL0::fillBuffer(peerDevice, levelzero.context, nullptr, 0, peerBuffer, copySize, BufferContents::Random, true));
    ze_ipc_mem_handle_t ipcHandle{};
    const ze_result_t getIpcHandleResult = zeMemGetIpcHandle(levelzero.context, peerBuffer, &ipcHandle);
    if (getIpcHandleResult == ZE_RESULT_ERROR_UNSUPPORTED_FEATURE) {
        ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, peerBuffer));
        return TestResult::DeviceNotCapable;
    }
    ASSERT_ZE_RESULT_SUCCESS(getIpcHandleResult);
    int ipcFileDescriptor{};
    std::memcpy(&ipcFileDescriptor, ipcHandle.data, sizeof(ipcFileDescriptor));
    const std::string serializedIpcHandle = HexHelper::toHex(reinterpret_cast<const uint8_t *>(ipcHandle.data), ZE_MAX_IPC_HANDLE_SIZE);

    ProcessGroup processes{"p2p_ipc_copy_workload_l0", 1};
    Process &importer = processes[0];
    importer.setName("Importer");
    importer.addArgument("iterations", std::to_string(arguments.iterations));
    importer.addArgument("deviceId", std::to_string(static_cast<size_t>(arguments.localDeviceId)));
    importer.addArgument("size", std::to_string(copySize));
    importer.addArgument("engine", EngineHelper::getEngineName(engine));
    importer.addArgument("useEvents", arguments.useEvents ? "1" : "0");
    importer.addArgument("writeToImport", direction == PeerCopyDirection::Write ? "1" : "0");
    importer.addArgument("importIpcHandle", serializedIpcHandle);
    importer.addHandleForInheritance(ipcFileDescriptor);

    processes.runAll();
    processes.waitForFinishAll();
    ASSERT_ZE_RESULT_SUCCESS(zeMemPutIpcHandle(levelzero.context, ipcHandle));
    const TestResult result = processes.getResultAll();
    if (result == TestResult::Success) {
        for (const uint64_t copyTime : importer.getMeasurements(arguments.iterations)) {
            statistics.pushValue(std::chrono::nanoseconds(copyTime), copySize, typeSelector.getUnit(), typeSelector.getType());
        }
    }
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, peerBuffer));
    return result;
}
