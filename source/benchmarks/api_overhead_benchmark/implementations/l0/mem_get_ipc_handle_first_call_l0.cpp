/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/usm_helper.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/mem_get_ipc_handle_first_call.h"

#include <deque>
#include <vector>

using namespace L0;

static TestResult run(const MemGetIpcHandleFirstCallArguments &arguments, Statistics &statistics) {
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

    std::vector<void *> allocations(arguments.iterations, nullptr);
    for (auto &allocation : allocations) {
        ASSERT_ZE_RESULT_SUCCESS(UsmHelper::allocateIpcExportable(arguments.sourcePlacement, levelzero, levelzero.device, sizeof(int32_t), &allocation));
    }

    std::deque<ze_ipc_mem_handle_t> openIpcHandles;
    for (auto i = 0u; i < arguments.iterations; i++) {
        if (openIpcHandles.size() == MemGetIpcHandleFirstCall::maxOpenIpcHandles) {
            ASSERT_ZE_RESULT_SUCCESS(zeMemPutIpcHandle(levelzero.context, openIpcHandles.front()));
            openIpcHandles.pop_front();
        }

        ze_ipc_mem_handle_t ipcHandle;
        timer.measureStart();
        ASSERT_ZE_RESULT_SUCCESS(zeMemGetIpcHandle(levelzero.context, allocations[i], &ipcHandle));
        timer.measureEnd();
        openIpcHandles.push_back(ipcHandle);

        statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType());
    }

    for (const auto &ipcHandle : openIpcHandles) {
        ASSERT_ZE_RESULT_SUCCESS(zeMemPutIpcHandle(levelzero.context, ipcHandle));
    }
    for (auto &allocation : allocations) {
        ASSERT_ZE_RESULT_SUCCESS(UsmHelper::deallocate(arguments.sourcePlacement, levelzero, allocation));
    }

    return TestResult::Success;
}

static RegisterTestCaseImplementation<MemGetIpcHandleFirstCall> registerTestCase(run, Api::L0);
