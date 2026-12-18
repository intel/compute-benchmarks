/*
 * Copyright (C) 2023-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/usm_helper.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"
#include "framework/utility/timer.h"

#include "definitions/mem_get_ipc_handle.h"

#include <gtest/gtest.h>

using namespace L0;

static TestResult run(const MemGetIpcHandleArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    LevelZero levelzero;
    Timer timer;
    if (levelzero.commandQueue == nullptr) {
        return TestResult::DeviceNotCapable;
    }

    if ((levelzero.getIpcProperties().flags & ZE_IPC_PROPERTY_FLAG_MEMORY) == 0) {
        return TestResult::DeviceNotCapable;
    }

    bool ipcExportSupported = false;
    ASSERT_ZE_RESULT_SUCCESS(UsmHelper::isIpcExportSupported(arguments.sourcePlacement, levelzero, levelzero.device, ipcExportSupported));
    if (!ipcExportSupported) {
        return TestResult::DeviceNotCapable;
    }

    std::vector<void *> allocations(arguments.AllocationsCount, nullptr);
    for (auto &allocation : allocations) {
        ASSERT_ZE_RESULT_SUCCESS(UsmHelper::allocateIpcExportable(arguments.sourcePlacement, levelzero, levelzero.device, sizeof(int32_t), &allocation));
        // Only the first zeMemGetIpcHandle of an allocation exports it to an OS
        // handle (a file descriptor on Linux, an NT handle on Windows) through the
        // kernel driver, at a cost that varies from run to run.
        ze_ipc_mem_handle_t ipcHandle;
        ASSERT_ZE_RESULT_SUCCESS(zeMemGetIpcHandle(levelzero.context, allocation, &ipcHandle));
    }

    for (auto i = 0u; i < arguments.iterations; i++) {
        timer.measureStart();
        for (int64_t j = 0; j < arguments.AllocationsCount; ++j) {
            ze_ipc_mem_handle_t pIpcHandle;
            ASSERT_ZE_RESULT_SUCCESS(zeMemGetIpcHandle(levelzero.context, allocations[j], &pIpcHandle));
        }
        timer.measureEnd();

        statistics.pushFractionalValue(Statistics::FractionalDuration(timer.get()) / arguments.AllocationsCount, typeSelector.getUnit(), typeSelector.getType());
    }

    for (int64_t i = 0; i < arguments.AllocationsCount; i++) {
        ASSERT_ZE_RESULT_SUCCESS(UsmHelper::deallocate(arguments.sourcePlacement, levelzero, allocations[i]));
    }

    return TestResult::Success;
}

static RegisterTestCaseImplementation<MemGetIpcHandle> registerTestCase(run, Api::L0);