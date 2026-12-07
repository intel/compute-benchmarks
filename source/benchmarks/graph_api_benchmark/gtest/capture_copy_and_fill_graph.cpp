/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/capture_copy_and_fill_graph.h"

#include "framework/enum/api.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<CaptureCopyAndFillGraph> registerTestCase{};

class CaptureCopyAndFillGraphTest : public ::testing::TestWithParam<std::tuple<Api, size_t>> {
};

TEST_P(CaptureCopyAndFillGraphTest, Test) {
    CaptureCopyAndFillGraphArguments args{};
    args.api = std::get<0>(GetParam());
    args.size = std::get<1>(GetParam());
    CaptureCopyAndFillGraph test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    CaptureCopyAndFillGraphTestLIMITED,
    CaptureCopyAndFillGraphTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values(1 * MemoryConstants::gigaByte, 4 * MemoryConstants::gigaByte, 16 * MemoryConstants::gigaByte, 64 * MemoryConstants::gigaByte)));