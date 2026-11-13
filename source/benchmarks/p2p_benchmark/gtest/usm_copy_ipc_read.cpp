/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/usm_copy_ipc_read.h"

#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"

#include <gtest/gtest.h>

[[maybe_unused]] static const inline RegisterTestCase<UsmCopyIpcRead> registerTestCase{};

class UsmCopyIpcReadTest : public ::testing::TestWithParam<std::tuple<Api, size_t, size_t, size_t, Engine, bool>> {
};

TEST_P(UsmCopyIpcReadTest, Test) {
    UsmCopyIpcReadArguments args;
    args.api = std::get<0>(GetParam());
    args.localDeviceId = std::get<1>(GetParam());
    args.peerDeviceId = std::get<2>(GetParam());
    args.size = std::get<3>(GetParam());
    args.engine = std::get<4>(GetParam());
    args.useEvents = std::get<5>(GetParam());

    UsmCopyIpcRead test;
    test.run(args);
}

using namespace MemoryConstants;
INSTANTIATE_TEST_SUITE_P(
    UsmCopyIpcReadTest,
    UsmCopyIpcReadTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values(0),
        ::testing::Values(1),
        ::testing::Values(256 * megaByte),
        ::testing::Values(Engine::Bcs0, Engine::Ccs0),
        ::testing::Values(true)));
