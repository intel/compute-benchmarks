/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/test_case/register_test_case.h"

#include "definitions/append_signal_external_semaphore.h"
#include "utility/l0/external_semaphore_utility_l0.h"

static TestResult run(const ExternalSemaphoreArguments &arguments, Statistics &statistics) {
    return measureExternalSemaphoreAppend(arguments, statistics, ExternalSemaphoreAppend::Signal);
}

static RegisterTestCaseImplementation<AppendSignalExternalSemaphore> registerTestCase(run, Api::L0);
