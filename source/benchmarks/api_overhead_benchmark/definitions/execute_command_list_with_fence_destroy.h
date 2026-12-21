/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/test_case/test_case.h"

#include <string>

struct ExecuteCommandListWithFenceDestroyArguments : TestCaseArgumentContainer {
    ExecuteCommandListWithFenceDestroyArguments() {}
};

struct ExecuteCommandListWithFenceDestroy : TestCase<ExecuteCommandListWithFenceDestroyArguments> {
    using TestCase<ExecuteCommandListWithFenceDestroyArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "ExecuteCommandListWithFenceDestroy";
    }

    size_t getDefaultCallsPerSample() const override {
        return 100;
    }

    std::string getHelp() const override {
        return "measures average CPU time of one zeFenceDestroy call, over a loop of " +
               std::to_string(getDefaultCallsPerSample()) +
               " calls per sample. Each fence is created and used in a command list execution before the measurement.";
    }
};
