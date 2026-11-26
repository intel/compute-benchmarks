/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/append_wait_external_semaphore.h"

#include "framework/test_case/register_test_case.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<AppendWaitExternalSemaphore> registerTestCase{};

class AppendWaitExternalSemaphoreTest : public ::testing::TestWithParam<size_t> {
};

TEST_P(AppendWaitExternalSemaphoreTest, Test) {
    ExternalSemaphoreArguments args{};
    args.api = Api::L0;
    args.semaphoreCount = GetParam();

    AppendWaitExternalSemaphore test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    AppendWaitExternalSemaphoreTest,
    AppendWaitExternalSemaphoreTest,
    ::testing::Values(1, 8));
