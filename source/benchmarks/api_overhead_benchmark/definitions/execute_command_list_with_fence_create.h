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

struct ExecuteCommandListWithFenceCreateArguments : TestCaseArgumentContainer {
    ExecuteCommandListWithFenceCreateArguments() {}
};

struct ExecuteCommandListWithFenceCreate : TestCase<ExecuteCommandListWithFenceCreateArguments> {
    using TestCase<ExecuteCommandListWithFenceCreateArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "ExecuteCommandListWithFenceCreate";
    }

    size_t getDefaultCallsPerSample() const override {
        return 100;
    }

    std::string getHelp() const override {
        return "measures average CPU time of one zeFenceCreate call, over a loop of " +
               std::to_string(getDefaultCallsPerSample()) +
               " calls per sample. Each fence is then used in a command list execution and destroyed, outside of the measurement.";
    }
};
