/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/test_case/test_case.h"

struct CaptureCopyAndFillGraphArguments : TestCaseArgumentContainer {
    ByteSizeArgument size;

    CaptureCopyAndFillGraphArguments()
        : size(*this, "size", "Size of the memory copy node and of the memory fill node") {}
};

struct CaptureCopyAndFillGraph : TestCase<CaptureCopyAndFillGraphArguments> {
    using TestCase<CaptureCopyAndFillGraphArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "CaptureCopyAndFillGraph";
    }

    std::string getHelp() const override {
        return "measures CPU time of capturing a graph with one memory copy node and one memory fill node on an in-order immediate command list created with the copy offload hint (Capture) "
               "and of instantiating it (Finalize). The copy and the fill use shared system memory that is reserved without backing pages, "
               "and the graph is never executed, so the time can be measured for sizes larger than the available memory. "
               "Requires a device that supports shared system memory access. Linux only.";
    }
};
