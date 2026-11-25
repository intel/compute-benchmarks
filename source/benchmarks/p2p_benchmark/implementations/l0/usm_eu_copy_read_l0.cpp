/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/usm_eu_copy_read.h"
#include "utility/l0/peer_copy_utility_l0.h"

static TestResult run(const UsmEuCopyReadArguments &arguments, Statistics &statistics) {
    return measurePeerCopies(arguments, {PeerCopy{PeerCopySubmitter::Local, PeerCopyDirection::Read, arguments.engine}}, PeerCopyOptions{PeerCopyKernel::GridStrideCopy, 0, 0}, statistics);
}

static RegisterTestCaseImplementation<UsmEuCopyRead> registerTestCase(run, Api::L0);
