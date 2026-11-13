/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/usm_copy_ipc_write.h"
#include "utility/l0/peer_copy_ipc_utility_l0.h"

static TestResult run(const UsmCopyIpcWriteArguments &arguments, Statistics &statistics) {
    return measurePeerCopyIpc(arguments, arguments.engine, PeerCopyDirection::Write, statistics);
}

static RegisterTestCaseImplementation<UsmCopyIpcWrite> registerTestCase(run, Api::L0);
