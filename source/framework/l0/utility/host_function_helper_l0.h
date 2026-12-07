/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/l0/utility/error.h"
#include "framework/test_case/test_result.h"

#include <level_zero/ze_api.h>

namespace L0 {
inline TestResult appendHostFunction(ze_command_list_handle_t commandList, ze_host_function_callback_t hostFunction, void *userData) {
    const ze_result_t result = zeCommandListAppendHostFunction(commandList, hostFunction, userData, nullptr, nullptr, 0, nullptr);
    if (result == ZE_RESULT_ERROR_UNSUPPORTED_FEATURE || result == ZE_RESULT_ERROR_UNINITIALIZED) {
        return TestResult::DriverFunctionNotFound;
    }
    ASSERT_ZE_RESULT_SUCCESS(result);
    return TestResult::Success;
}
} // namespace L0
