/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/test_case/test_case.h"

#include "definitions/peer_copy_pairs_arguments.h"

#include <optional>

struct UsmEuCopyConcurrentPairsWriteArguments : PeerCopyPairsArguments {
    UsmEuCopyConcurrentPairsWriteArguments()
        : PeerCopyPairsArguments(computeEnginesHelp) {}

    bool validateArgumentsExtra() const override {
        return PeerCopyPairsArguments::validateArgumentsExtra() && isValidKernelCopy() && hasEngineForEveryCopy();
    }
};

struct UsmEuCopyConcurrentPairsWrite : TestCase<UsmEuCopyConcurrentPairsWriteArguments> {
    using TestCase<UsmEuCopyConcurrentPairsWriteArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmEuCopyConcurrentPairsWrite";
    }

    std::optional<size_t> getDefaultIterations() const override {
        return 10u;
    }

    std::string getHelp() const override {
        return "allocates unified device memory buffers on the root devices of every pair and measures the bandwidth of one copy per pair, all at the same time, in which the local device writes to the peer device with the copy_grid_stride kernel from p2p_benchmark_reduce_copy.cl, launched with one work-group of up to 512 work-items per subslice, on an immediate command list. Each copy runs on its own compute engine of the device that submits it. "
               "The copies are released together by one host-signalled event. Reports each copy and 'AllPairs', the bytes of all copies "
               "divided by the time until the last copy completes, which is always measured with the CPU timer. "
               "A device pair given in both orders, for example 0:1_1:0_2:3_3:2, copies in both directions.";
    }
};
