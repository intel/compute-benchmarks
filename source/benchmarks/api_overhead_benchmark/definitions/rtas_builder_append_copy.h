/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/test_case/test_case.h"
#include "framework/utility/common_help_message.h"

struct RTASBuilderAppendCopyArguments : TestCaseArgumentContainer {
    PositiveIntegerArgument appendCount;
    BooleanArgument useEvent;
    BooleanArgument forceBlitter;

    RTASBuilderAppendCopyArguments()
        : appendCount(*this, "appendCount", "Number of appends to run"),
          useEvent(*this, "event", "Pass output event to the append call"),
          forceBlitter(*this, "forceBlitter", CommonHelpMessage::forceBlitter()) {}
};

struct RTASBuilderAppendCopy : TestCase<RTASBuilderAppendCopyArguments> {
    using TestCase<RTASBuilderAppendCopyArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "RTASBuilderAppendCopy";
    }

    std::string getHelp() const override {
        return "measures time spent in zeRTASBuilderCommandListAppendCopyExt on CPU. "
               "The copied ray tracing acceleration structure holds one triangle and is built on the host before the measurement. "
               "Requires the ZE_extension_rtas extension and the ray tracing library of the driver.";
    }
};
