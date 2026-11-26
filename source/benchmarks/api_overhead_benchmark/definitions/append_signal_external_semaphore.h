/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/test_case/test_case.h"

#include "definitions/external_semaphore_arguments.h"

struct AppendSignalExternalSemaphore : TestCase<ExternalSemaphoreArguments> {
    using TestCase<ExternalSemaphoreArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "AppendSignalExternalSemaphore";
    }

    std::string getHelp() const override {
        return "measures time spent in zeCommandListAppendSignalExternalSemaphoreExt on CPU. "
               "Each signal is followed by a wait on the same semaphores appended outside the measurement, because the extension does not support repeated signals. "
               "The semaphores are Vulkan timeline semaphores, imported through file descriptors on Linux and through Win32 handles on Windows.";
    }

    bool hasFixedIterationCount() const override {
        return true;
    }
};
