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

struct UsmCopyIpcWriteArguments : PeerCopyArguments {
    EngineArgument engine;

    UsmCopyIpcWriteArguments()
        : engine(*this, "engine", "Engine of the local device, which writes to the buffer of the peer process") {}
};

struct UsmCopyIpcWrite : TestCase<UsmCopyIpcWriteArguments> {
    using TestCase<UsmCopyIpcWriteArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmCopyIpcWrite";
    }

    std::string getHelp() const override {
        return "allocates a unified device memory buffer on the peer root device, shares it with a child process through an IPC memory handle and measures the bandwidth of a copy that the child process submits on the local device with an immediate command list, from its own buffer on the local device to the imported buffer, so the local device writes to the memory of another process on the peer. The child process measures the copies and reports them to the benchmark.";
    }

    bool hasFixedIterationCount() const override {
        return true;
    }
};
