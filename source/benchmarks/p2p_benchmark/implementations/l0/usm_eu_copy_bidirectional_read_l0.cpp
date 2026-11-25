/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/usm_eu_copy_bidirectional_read.h"
#include "utility/l0/peer_copy_utility_l0.h"

static TestResult run(const UsmEuCopyBidirectionalReadArguments &arguments, Statistics &statistics) {
    return measurePeerCopies(arguments, {PeerCopy{PeerCopySubmitter::Local, PeerCopyDirection::Read, arguments.localEngine}, PeerCopy{PeerCopySubmitter::Peer, PeerCopyDirection::Read, arguments.peerEngine}}, PeerCopyOptions{PeerCopyKernel::GridStrideCopy, 0, 0}, statistics);
}

static RegisterTestCaseImplementation<UsmEuCopyBidirectionalRead> registerTestCase(run, Api::L0);
