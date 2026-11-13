/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/enum/engine_argument.h"
#include "framework/test_case/test_case.h"

#include "definitions/peer_copy_arguments.h"

struct UsmCopyIpcReadArguments : PeerCopyArguments {
    EngineArgument engine;

    UsmCopyIpcReadArguments()
        : engine(*this, "engine", "Engine of the local device, which reads from the buffer of the peer process") {}
};

struct UsmCopyIpcRead : TestCase<UsmCopyIpcReadArguments> {
    using TestCase<UsmCopyIpcReadArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmCopyIpcRead";
    }

    std::string getHelp() const override {
        return "allocates a unified device memory buffer on the peer root device, shares it with a child process through an IPC memory handle and measures the bandwidth of a copy that the child process submits on the local device with an immediate command list, from the imported buffer to its own buffer on the local device, so the local device reads from the memory of another process on the peer. The child process measures the copies and reports them to the benchmark.";
    }

    bool hasFixedIterationCount() const override {
        return true;
    }
};
