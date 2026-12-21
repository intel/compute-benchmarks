/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/enum/usm_memory_placement_argument.h"
#include "framework/test_case/test_case.h"

#include <string>

struct MemGetIpcHandleFirstCallArguments : TestCaseArgumentContainer {
    UsmMemoryPlacementArgument sourcePlacement;

    MemGetIpcHandleFirstCallArguments()
        : sourcePlacement(*this, "src", "Placement of the source buffer") {}

    bool validateArgumentsExtra() const override {
        return supportsIpcMemoryHandle(this->sourcePlacement);
    }
};

struct MemGetIpcHandleFirstCall : TestCase<MemGetIpcHandleFirstCallArguments> {
    using TestCase<MemGetIpcHandleFirstCallArguments>::TestCase;

    // Each open handle holds a file descriptor on Linux. When the file descriptor
    // table of a multithreaded process grows, the kernel waits for an RCU grace
    // period, which takes milliseconds. Drivers can grow the table in advance for
    // 10% of the file descriptor limit, which is 102 at the default limit of 1024.
    static constexpr size_t maxOpenIpcHandles = 96;

    std::string getTestCaseName() const override {
        return "MemGetIpcHandleFirstCall";
    }

    std::string getHelp() const override {
        return "measures time spent in the first zeMemGetIpcHandle on an allocation on CPU. On Linux the call exports the allocation to a "
               "file descriptor. On Windows the driver creates the NT handle when the allocation is made, so the call only registers it. "
               "Each iteration uses a new allocation. Up to " +
               std::to_string(maxOpenIpcHandles) +
               " IPC handles stay open at a time, so on Linux the number of open file descriptors grows during the measurement, as in an "
               "application that shares many allocations.";
    }

    bool hasFixedIterationCount() const override {
        return true;
    }
};
