/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/mem_get_ipc_handle_first_call.h"

#include "framework/test_case/register_test_case.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<MemGetIpcHandleFirstCall> registerTestCase{};

class MemGetIpcHandleFirstCallTest : public ::testing::TestWithParam<UsmMemoryPlacement> {
};

TEST_P(MemGetIpcHandleFirstCallTest, Test) {
    MemGetIpcHandleFirstCallArguments args{};
    args.api = Api::L0;
    args.sourcePlacement = GetParam();
    MemGetIpcHandleFirstCall test;
    test.run(args);
}

INSTANTIATE_TEST_SUITE_P(
    MemGetIpcHandleFirstCallTest,
    MemGetIpcHandleFirstCallTest,
    ::testing::Values(UsmMemoryPlacement::Device));
