/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/rtas_builder_append_copy.h"

#include "framework/test_case/register_test_case.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<RTASBuilderAppendCopy> registerTestCase{};

class RTASBuilderAppendCopyTest : public ::testing::TestWithParam<std::tuple<size_t, bool, bool>> {
};

TEST_P(RTASBuilderAppendCopyTest, Test) {
    RTASBuilderAppendCopyArguments args{};
    args.api = Api::L0;
    args.appendCount = std::get<0>(GetParam());
    args.useEvent = std::get<1>(GetParam());
    args.forceBlitter = std::get<2>(GetParam());

    RTASBuilderAppendCopy test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    RTASBuilderAppendCopyTest,
    RTASBuilderAppendCopyTest,
    ::testing::Combine(
        ::testing::Values(100),
        ::testing::Values(false, true),
        ::testing::Values(false, true)));
