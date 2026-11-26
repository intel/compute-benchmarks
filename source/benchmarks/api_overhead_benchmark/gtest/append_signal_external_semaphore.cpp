/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/append_signal_external_semaphore.h"

#include "framework/test_case/register_test_case.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<AppendSignalExternalSemaphore> registerTestCase{};

class AppendSignalExternalSemaphoreTest : public ::testing::TestWithParam<size_t> {
};

TEST_P(AppendSignalExternalSemaphoreTest, Test) {
    ExternalSemaphoreArguments args{};
    args.api = Api::L0;
    args.semaphoreCount = GetParam();

    AppendSignalExternalSemaphore test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    AppendSignalExternalSemaphoreTest,
    AppendSignalExternalSemaphoreTest,
    ::testing::Values(1, 8));
