/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/l0/utility/mutable_command_helper_l0.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/command_list_get_next_command_id_with_kernels.h"

#include <gtest/gtest.h>

using namespace L0;

namespace {

constexpr ze_mutable_command_exp_flags_t supportedFlags =
    ZE_MUTABLE_COMMAND_EXP_FLAG_KERNEL_ARGUMENTS |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GROUP_COUNT |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GROUP_SIZE |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GLOBAL_OFFSET |
    ZE_MUTABLE_COMMAND_EXP_FLAG_SIGNAL_EVENT |
    ZE_MUTABLE_COMMAND_EXP_FLAG_WAIT_EVENTS |
    ZE_MUTABLE_COMMAND_EXP_FLAG_KERNEL_INSTRUCTION |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GRAPH_ARGUMENTS;

constexpr ze_mutable_command_exp_flags_t kernelMutationRequiredFlags =
    ZE_MUTABLE_COMMAND_EXP_FLAG_KERNEL_ARGUMENTS |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GROUP_COUNT |
    ZE_MUTABLE_COMMAND_EXP_FLAG_GROUP_SIZE;

ze_mutable_command_exp_flags_t addKernelMutationRequiredFlags(ze_mutable_command_exp_flags_t flags) {
    if (flags & ZE_MUTABLE_COMMAND_EXP_FLAG_KERNEL_INSTRUCTION) {
        return flags | kernelMutationRequiredFlags;
    }
    return flags;
}

ze_mutable_command_exp_flags_t removeKernelInstructionWithoutRequiredFlags(ze_mutable_command_exp_flags_t flags) {
    if ((flags & kernelMutationRequiredFlags) != kernelMutationRequiredFlags) {
        return flags & ~ZE_MUTABLE_COMMAND_EXP_FLAG_KERNEL_INSTRUCTION;
    }
    return flags;
}

} // namespace

static TestResult run(const CommandListGetNextCommandIdWithKernelsArguments &arguments, Statistics &statistics) {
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

    if (!levelzero.isMclExtensionAvailable(1, 1)) {
        return TestResult::DeviceNotCapable;
    }

    const MutableCommandFlag requestedFlag = static_cast<MutableCommandFlag>(arguments.mutableCommandFlag);
    const ze_mutable_command_exp_flags_t requestedFlags = addKernelMutationRequiredFlags(MutableCommandHelper::toMutableCommandFlags(requestedFlag, supportedFlags));
    if (requestedFlags == 0) {
        return TestResult::InvalidArgs;
    }

    const ze_mutable_command_exp_flags_t deviceFlags = levelzero.getDeviceMclProperties().mutableCommandFlags;
    const ze_mutable_command_exp_flags_t mutationFlags = removeKernelInstructionWithoutRequiredFlags(MutableCommandHelper::selectDeviceMutableCommandFlags(requestedFlag, requestedFlags, deviceFlags));
    if (mutationFlags == 0) {
        return TestResult::DeviceNotCapable;
    }

    ze_command_list_handle_t mutableCmdList = nullptr;
    ze_mutable_command_list_exp_desc_t mutableCmdListExpDesc{
        ZE_STRUCTURE_TYPE_MUTABLE_COMMAND_LIST_EXP_DESC, nullptr, 0};
    ze_command_list_desc_t cmdListDesc = {ZE_STRUCTURE_TYPE_COMMAND_LIST_DESC,
                                          &mutableCmdListExpDesc, 0};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreate(levelzero.context, levelzero.device, &cmdListDesc, &mutableCmdList));

    std::vector<ze_kernel_handle_t> kernels(arguments.numKernels, nullptr);
    ze_module_handle_t module = nullptr;
    auto kernelLoadRes = L0::KernelHelper::loadKernel(levelzero, "api_overhead_benchmark_eat_time.cl", "eat_time", &kernels[0], &module, nullptr);
    if (kernelLoadRes != TestResult::Success) {
        return kernelLoadRes;
    }
    ze_kernel_desc_t kernelDesc{ZE_STRUCTURE_TYPE_KERNEL_DESC};
    kernelDesc.pKernelName = "eat_time";
    for (size_t i = 1; i < arguments.numKernels; i++) {
        ASSERT_ZE_RESULT_SUCCESS(zeKernelCreate(module, &kernelDesc, &kernels[i]));
    }

    for (size_t i = 0; i < arguments.numKernels; i++) {
        ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(kernels[i], 0, sizeof(int), &i));
        ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(kernels[i], 1u, 1u, 1u));
    }

    ze_mutable_command_id_exp_desc_t commandIdDesc = {
        ZE_STRUCTURE_TYPE_MUTABLE_COMMAND_ID_EXP_DESC, nullptr, mutationFlags};
    uint64_t mutableKernelCommandId = 0;

    for (auto j = 0u; j < arguments.iterations; j++) {
        timer.measureStart();
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListGetNextCommandIdWithKernelsExp(
            mutableCmdList, &commandIdDesc, static_cast<uint32_t>(kernels.size()), kernels.data(), &mutableKernelCommandId));
        timer.measureEnd();

        statistics.pushValue(timer.get(), typeSelector.getUnit(), typeSelector.getType());
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListReset(mutableCmdList));
    }

    for (auto kernel : kernels) {
        if (kernel) {
            ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(kernel));
        }
    }

    if (module) {
        ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(module));
    }

    if (mutableCmdList) {
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(mutableCmdList));
    }

    return TestResult::Success;
}

static RegisterTestCaseImplementation<CommandListGetNextCommandIdWithKernels> registerTestCase(run, Api::L0);