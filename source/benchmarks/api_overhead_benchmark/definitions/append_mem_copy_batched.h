/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/argument/enum/copy_direction_argument.h"
#include "framework/test_case/test_case.h"

struct AppendMemCopyBatchedArguments : TestCaseArgumentContainer {
    CopyDirectionArgument direction;
    ByteSizeArgument size;
    Uint32Argument appendCount;
    BooleanArgument useProfiling;

    AppendMemCopyBatchedArguments()
        : direction(*this, "direction", "Direction of the copies between non-USM host memory and device memory"),
          size(*this, "size", "Size of memory to copy in each append"),
          appendCount(*this, "appendCount", "Number of appends to run before the host synchronization, each with a different non-USM host buffer"),
          useProfiling(*this, "useProfiling", "Signal a counter-based event with device timestamps instead of one without timestamps") {}
};

struct AppendMemCopyBatched : TestCase<AppendMemCopyBatchedArguments> {
    using TestCase<AppendMemCopyBatchedArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "AppendMemCopyBatched";
    }

    std::string getHelp() const override {
        return "measures time on CPU from the first of appendCount zeCommandListAppendMemoryCopy calls on an in-order immediate command list "
               "to the end of zeCommandListHostSynchronize, divided by appendCount. Each copy is between device memory and a different "
               "non-USM host buffer and signals the same counter-based event.";
    }
};
