/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/configuration.h"
#include "framework/l0/levelzero.h"
#include "framework/test_case/test_result.h"
#include "framework/utility/statistics.h"
#include "framework/utility/timer.h"

#include "definitions/external_semaphore_arguments.h"
#include "utility/l0/vulkan_timeline_semaphores_l0.h"

#include <level_zero/ze_api.h>
#include <limits>
#include <vector>

enum class ExternalSemaphoreAppend {
    Signal,
    Wait,
};

inline TestResult measureExternalSemaphoreAppend(const ExternalSemaphoreArguments &arguments, Statistics &statistics, ExternalSemaphoreAppend measuredAppend) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    L0::LevelZero levelzero;
    if (!levelzero.isExtensionSupported(ZE_EXTERNAL_SEMAPHORES_EXTENSION_NAME)) {
        return TestResult::DeviceNotCapable;
    }
    Timer timer;

    const uint32_t semaphoreCount = static_cast<uint32_t>(arguments.semaphoreCount);
    VulkanTimelineSemaphores vulkanSemaphores;
    if (const TestResult result = vulkanSemaphores.create(levelzero.device, semaphoreCount);
        result != TestResult::Success) {
        return result;
    }

    std::vector<ze_external_semaphore_ext_handle_t> semaphores(semaphoreCount);
    for (auto i = 0u; i < semaphoreCount; ++i) {
        ze_external_semaphore_ext_desc_t semaphoreDesc{ZE_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_EXT_DESC};
#if defined(_WIN32)
        ze_external_semaphore_win32_ext_desc_t win32HandleDesc{ZE_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_WIN32_EXT_DESC};
        if (const TestResult result = vulkanSemaphores.exportWin32Handle(i, win32HandleDesc.handle); result != TestResult::Success) {
            return result;
        }
        semaphoreDesc.pNext = &win32HandleDesc;
        semaphoreDesc.flags = ZE_EXTERNAL_SEMAPHORE_EXT_FLAG_VK_TIMELINE_SEMAPHORE_WIN32;
        const ze_result_t importResult = zeDeviceImportExternalSemaphoreExt(levelzero.device, &semaphoreDesc, &semaphores[i]);
        CloseHandle(win32HandleDesc.handle); // the exported NT handle stays owned by the application
        ASSERT_ZE_RESULT_SUCCESS(importResult);
#else
        ze_external_semaphore_fd_ext_desc_t fileDescriptorDesc{ZE_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_FD_EXT_DESC};
        if (const TestResult result = vulkanSemaphores.exportFileDescriptor(i, fileDescriptorDesc.fd); result != TestResult::Success) {
            return result;
        }
        semaphoreDesc.pNext = &fileDescriptorDesc;
        semaphoreDesc.flags = ZE_EXTERNAL_SEMAPHORE_EXT_FLAG_VK_TIMELINE_SEMAPHORE_FD;
        ASSERT_ZE_RESULT_SUCCESS(zeDeviceImportExternalSemaphoreExt(levelzero.device, &semaphoreDesc, &semaphores[i])); // Level Zero takes ownership of the fd and closes it
#endif
    }

    ze_command_queue_desc_t commandQueueDesc{ZE_STRUCTURE_TYPE_COMMAND_QUEUE_DESC};
    commandQueueDesc.ordinal = levelzero.commandQueueDesc.ordinal;
    commandQueueDesc.index = levelzero.commandQueueDesc.index;
    commandQueueDesc.flags = ZE_COMMAND_QUEUE_FLAG_IN_ORDER;
    commandQueueDesc.mode = ZE_COMMAND_QUEUE_MODE_ASYNCHRONOUS;
    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(levelzero.context, levelzero.device, &commandQueueDesc, &cmdList));

    std::vector<ze_external_semaphore_signal_params_ext_t> signalParams(semaphoreCount, {ZE_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_SIGNAL_PARAMS_EXT});
    std::vector<ze_external_semaphore_wait_params_ext_t> waitParams(semaphoreCount, {ZE_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_WAIT_PARAMS_EXT});
    for (auto i = 0u; i < arguments.iterations; ++i) {
        const uint64_t value = static_cast<uint64_t>(i) + 1u;
        for (auto j = 0u; j < semaphoreCount; ++j) {
            signalParams[j].value = value;
            waitParams[j].value = value;
        }

        if (measuredAppend == ExternalSemaphoreAppend::Signal) {
            timer.measureStart();
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendSignalExternalSemaphoreExt(cmdList, semaphoreCount, semaphores.data(), signalParams.data(), nullptr, 0, nullptr));
            timer.measureEnd();
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendWaitExternalSemaphoreExt(cmdList, semaphoreCount, semaphores.data(), waitParams.data(), nullptr, 0, nullptr));
        } else {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendSignalExternalSemaphoreExt(cmdList, semaphoreCount, semaphores.data(), signalParams.data(), nullptr, 0, nullptr));
            timer.measureStart();
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendWaitExternalSemaphoreExt(cmdList, semaphoreCount, semaphores.data(), waitParams.data(), nullptr, 0, nullptr));
            timer.measureEnd();
        }
        statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType());
    }

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(cmdList, std::numeric_limits<uint64_t>::max()));
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    for (const ze_external_semaphore_ext_handle_t semaphore : semaphores) {
        ASSERT_ZE_RESULT_SUCCESS(zeDeviceReleaseExternalSemaphoreExt(semaphore));
    }
    return TestResult::Success;
}
