/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/usm_eu_copy_concurrent_pairs_write.h"
#include "utility/l0/peer_copy_pairs_utility_l0.h"

static TestResult run(const UsmEuCopyConcurrentPairsWriteArguments &arguments, Statistics &statistics) {
    return measurePeerCopyPairs(arguments, PeerCopyDirection::Write, PeerCopyKernel::GridStrideCopy, statistics);
}

static RegisterTestCaseImplementation<UsmEuCopyConcurrentPairsWrite> registerTestCase(run, Api::L0);
