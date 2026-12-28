/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/append_mem_copy_batched.h"

#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<AppendMemCopyBatched> registerTestCase{};

class AppendMemCopyBatchedTest : public ::testing::TestWithParam<std::tuple<CopyDirection, size_t, uint32_t, bool>> {
};

TEST_P(AppendMemCopyBatchedTest, Test) {
    AppendMemCopyBatchedArguments args{};
    args.api = Api::L0;
    args.direction = std::get<0>(GetParam());
    args.size = std::get<1>(GetParam());
    args.appendCount = std::get<2>(GetParam());
    args.useProfiling = std::get<3>(GetParam());

    AppendMemCopyBatched test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    AppendMemCopyBatchedTest,
    AppendMemCopyBatchedTest,
    ::testing::Combine(
        ::testing::Values(CopyDirection::HostToDevice, CopyDirection::DeviceToHost),
        ::testing::Values(4 * MemoryConstants::kiloByte),
        ::testing::Values(1000),
        ::testing::Values(false, true)));
