/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/argument/engine_bitmask_argument.h"
#include "framework/test_case/test_case.h"

struct ZMultiQueueGraphSubmissionArguments : TestCaseArgumentContainer {
    CcsBitmaskArgument ccsMask;
    BcsBitmaskArgument bcsMask;
    BooleanArgument useHpCopyEngine;
    PositiveIntegerArgument graphCount;

    ZMultiQueueGraphSubmissionArguments()
        : ccsMask(*this, "ccsMask", "A bit mask for selecting compute engines the graph forks to, rightmost bit is CCS0. Engines that the device does not have are skipped"),
          bcsMask(*this, "bcsMask", "A bit mask for selecting copy engines the graph forks to, rightmost bit is the first copy engine reported by the driver. Engines that the device does not have are skipped"),
          useHpCopyEngine(*this, "useHpCopyEngine", "Adds one more branch for the first copy engine reported by the driver, on a list created with high priority"),
          graphCount(*this, "graphCount", "Count of independent graphs, each with its own command lists, replayed one after another from one thread. Graphs on a shared hardware context wait for the graphs before them") {
        this->graphCount = 1;
    }

    bool validateArgumentsExtra() const override {
        return CcsBitmaskArgument::Bitset(this->ccsMask).any() || BcsBitmaskArgument::Bitset(this->bcsMask).any() || this->useHpCopyEngine;
    }
};

struct ZMultiQueueGraphSubmission : TestCase<ZMultiQueueGraphSubmissionArguments> {
    using TestCase<ZMultiQueueGraphSubmissionArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "ZMultiQueueGraphSubmission";
    }

    std::string getHelp() const override {
        return "replays graphCount graphs from one thread, each forking from CCS0 to the engines from ccsMask and bcsMask, "
               "and measures the time from the replay call to the start of each list, the fork time of each branch and "
               "the CPU time of the replay calls.";
    }
};
