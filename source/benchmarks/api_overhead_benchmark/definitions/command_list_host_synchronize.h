/*
 * Copyright (C) 2023-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/test_case/test_case.h"

#include <string>

struct CommandListHostSynchronizeArguments : TestCaseArgumentContainer {
    BooleanArgument useBarrierBeforeSync;

    CommandListHostSynchronizeArguments()
        : useBarrierBeforeSync(*this, "UseBarrierBeforeSync", "Append an event-signalling-barrier before synchronization") {}
};

struct CommandListHostSynchronize : TestCase<CommandListHostSynchronizeArguments> {
    using TestCase<CommandListHostSynchronizeArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "CommandListHostSynchronize";
    }

    size_t getDefaultCallsPerSample() const override {
        return 1000;
    }

    std::string getHelp() const override {
        return "measures CPU time spent in zeCommandListHostSynchronize. Without the barrier, reports the average time of one call, over a loop of " +
               std::to_string(getDefaultCallsPerSample()) +
               " calls per sample. Optionally, adds an event-signalling barrier and waits for the event, before calling zeCommandListHostSynchronize once per sample.";
    }
};
