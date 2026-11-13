/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/usm_copy_ipc_read.h"
#include "utility/l0/peer_copy_ipc_utility_l0.h"

static TestResult run(const UsmCopyIpcReadArguments &arguments, Statistics &statistics) {
    return measurePeerCopyIpc(arguments, arguments.engine, PeerCopyDirection::Read, statistics);
}

static RegisterTestCaseImplementation<UsmCopyIpcRead> registerTestCase(run, Api::L0);
