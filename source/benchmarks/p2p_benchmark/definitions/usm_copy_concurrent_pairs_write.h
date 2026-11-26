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

struct UsmCopyConcurrentPairsWriteArguments : PeerCopyPairsArguments {};

struct UsmCopyConcurrentPairsWrite : TestCase<UsmCopyConcurrentPairsWriteArguments> {
    using TestCase<UsmCopyConcurrentPairsWriteArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmCopyConcurrentPairsWrite";
    }

    std::optional<size_t> getDefaultIterations() const override {
        return 10u;
    }

    std::string getHelp() const override {
        return "allocates unified device memory buffers on the root devices of every pair and measures the bandwidth of one copy per pair, all at the same time, in which the local device writes to the peer device. Every copy has its own immediate command list on the engine that --engines gives it. Copies that share an engine, for example 0:1_0:2_0:3 with one engine, may run one after another instead of at the same time, depending on the device and the driver. "
               "The copies are released together by one host-signalled event. Reports each copy and 'AllPairs', the bytes of all copies "
               "divided by the time until the last copy completes, which is always measured with the CPU timer. "
               "A device pair given in both orders, for example 0:1_1:0_2:3_3:2, copies in both directions.";
    }
};
