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

struct DriverGetArguments : TestCaseArgumentContainer {
    BooleanArgument getDriverCount;

    DriverGetArguments()
        : getDriverCount(*this, "getDriverCount", "Whether to measure driver count or driver get") {}
};

struct DriverGet : TestCase<DriverGetArguments> {
    using TestCase<DriverGetArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "DriverGet";
    }

    size_t getDefaultCallsPerSample() const override {
        return 1000;
    }

    std::string getHelp() const override {
        return "measures average CPU time of one zeDriverGet call, over a loop of " +
               std::to_string(getDefaultCallsPerSample()) + " calls per sample.";
    }
};
