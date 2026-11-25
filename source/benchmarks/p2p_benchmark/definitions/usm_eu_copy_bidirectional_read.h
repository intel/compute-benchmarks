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

struct UsmEuCopyBidirectionalReadArguments : PeerCopyArguments {
    EngineArgument localEngine;
    EngineArgument peerEngine;

    UsmEuCopyBidirectionalReadArguments()
        : localEngine(*this, "localEngine", "Compute engine of the local device, which reads from the peer"),
          peerEngine(*this, "peerEngine", "Compute engine of the peer device, which reads from the local device") {}

    bool validateArgumentsExtra() const override {
        return PeerCopyArguments::validateArgumentsExtra() && isComputeEngine(localEngine) && isComputeEngine(peerEngine) && isValidReduceCopySize(size);
    }
};

struct UsmEuCopyBidirectionalRead : TestCase<UsmEuCopyBidirectionalReadArguments> {
    using TestCase<UsmEuCopyBidirectionalReadArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmEuCopyBidirectionalRead";
    }

    std::optional<size_t> getDefaultIterations() const override {
        return 10u;
    }

    std::string getHelp() const override {
        return "allocates unified device memory buffers on two root devices and measures the bandwidth of EU reads in "
               "both directions at the same time, each device reading from the other. The copy_grid_stride kernel from "
               "p2p_benchmark_reduce_copy.cl is launched once on an immediate command list of a compute engine of each "
               "device with one work-group of up to 512 work-items per subslice, each work-item copying 16 bytes at a "
               "time in a loop over the buffer. The copies are released together by one host-signalled event. Reports each copy and 'AllCopies', "
               "the bytes of both copies divided by the time until the last copy completes, which is always measured "
               "with the CPU timer.";
    }
};
