/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/argument/enum/event_scope_argument.h"
#include "framework/test_case/test_case.h"

#include <string>

struct EventQueryStatusArguments : TestCaseArgumentContainer {
    BooleanArgument eventSignaled;

    EventQueryStatusArguments() : eventSignaled(*this, "eventSignaled", "Event will be set as signaled") {}
};

struct EventQueryStatus : TestCase<EventQueryStatusArguments> {
    using TestCase<EventQueryStatusArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "EventQueryStatus";
    }

    size_t getDefaultCallsPerSample() const override {
        return 1000;
    }

    std::string getHelp() const override {
        return "Measures time spent to query event status. A signaled event is queried in a loop of " +
               std::to_string(getDefaultCallsPerSample()) +
               " calls per sample and the average time of one call is reported. An event that is not signaled is queried once per sample.";
    }
};
