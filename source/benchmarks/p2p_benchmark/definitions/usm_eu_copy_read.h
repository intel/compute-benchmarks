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

#include <optional>

struct UsmEuCopyReadArguments : PeerCopyArguments {
    EngineArgument engine;

    UsmEuCopyReadArguments()
        : engine(*this, "engine", "Compute engine of the local device, which reads from the peer") {}

    bool validateArgumentsExtra() const override {
        return PeerCopyArguments::validateArgumentsExtra() && isComputeEngine(engine) && isValidReduceCopySize(size);
    }
};

struct UsmEuCopyRead : TestCase<UsmEuCopyReadArguments> {
    using TestCase<UsmEuCopyReadArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmEuCopyRead";
    }

    std::optional<size_t> getDefaultIterations() const override {
        return 10u;
    }

    std::string getHelp() const override {
        return "allocates unified device memory buffers on two root devices and measures the bandwidth of EU reads by "
               "the local device from the peer device. The copy_grid_stride kernel from p2p_benchmark_reduce_copy.cl, launched "
               "once on an immediate command list of a compute engine of the local device with one work-group of up to 512 "
               "work-items per subslice, loads the peer buffer and stores it to the local buffer, each work-item copying "
               "16 bytes at a time in a loop over the buffer.";
    }
};
