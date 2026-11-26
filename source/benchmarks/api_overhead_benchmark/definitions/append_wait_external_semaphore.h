/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/test_case/test_case.h"

#include "definitions/external_semaphore_arguments.h"

struct AppendWaitExternalSemaphore : TestCase<ExternalSemaphoreArguments> {
    using TestCase<ExternalSemaphoreArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "AppendWaitExternalSemaphore";
    }

    std::string getHelp() const override {
        return "measures time spent in zeCommandListAppendWaitExternalSemaphoreExt on CPU. "
               "Each wait follows a signal of the same semaphores appended outside the measurement, because the extension requires the signal first. "
               "The semaphores are Vulkan timeline semaphores, imported through file descriptors on Linux and through Win32 handles on Windows.";
    }

    bool hasFixedIterationCount() const override {
        return true;
    }
};
