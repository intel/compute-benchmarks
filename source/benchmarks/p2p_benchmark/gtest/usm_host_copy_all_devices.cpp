/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "definitions/usm_host_copy_all_devices.h"

#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"

#include <gtest/gtest.h>
#include <utility>

[[maybe_unused]] static const inline RegisterTestCase<UsmHostCopyAllDevices> registerTestCase{};

class UsmHostCopyAllDevicesTest : public ::testing::TestWithParam<std::tuple<Api, std::bitset<maxHostCopyDeviceCount>, size_t, size_t, CopyDirection, bool, std::pair<Engine, Engine>, bool, HostPlacement, bool>> {
};

TEST_P(UsmHostCopyAllDevicesTest, Test) {
    UsmHostCopyAllDevicesArguments args;
    args.api = std::get<0>(GetParam());
    args.devices = std::get<1>(GetParam());
    args.measuredDevice = std::get<2>(GetParam());
    args.size = std::get<3>(GetParam());
    args.measuredDirection = std::get<4>(GetParam());
    args.bidirectional = std::get<5>(GetParam());
    args.h2dEngine = std::get<6>(GetParam()).first;
    args.d2hEngine = std::get<6>(GetParam()).second;
    args.useKernel = std::get<7>(GetParam());
    args.hostPlacement = std::get<8>(GetParam());
    args.useEvents = std::get<9>(GetParam());

    if (!args.validateArgumentsExtra()) {
        GTEST_SKIP();
    }

    UsmHostCopyAllDevices test;
    test.run(args);
}

using namespace MemoryConstants;
INSTANTIATE_TEST_SUITE_P(
    UsmHostCopyAllDevicesTest,
    UsmHostCopyAllDevicesTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values("1111"),
        ::testing::Values(0, 1, 2, 3),
        ::testing::Values(128 * megaByte),
        ::testing::Values(CopyDirection::HostToDevice, CopyDirection::DeviceToHost),
        ::testing::Values(false),
        ::testing::Values(std::make_pair(Engine::Ccs0, Engine::Ccs0),
                          std::make_pair(Engine::Ccs1, Engine::Ccs1),
                          std::make_pair(Engine::Bcs0, Engine::Bcs0),
                          std::make_pair(Engine::Bcs1, Engine::Bcs1)),
        ::testing::Values(false),
        ::testing::Values(HostPlacement::PerDeviceContext, HostPlacement::SharedContext),
        ::testing::Values(true)));

INSTANTIATE_TEST_SUITE_P(
    UsmHostCopyAllDevicesBidirectionalTest,
    UsmHostCopyAllDevicesTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values("1111"),
        ::testing::Values(0, 1, 2, 3),
        ::testing::Values(128 * megaByte),
        ::testing::Values(CopyDirection::HostToDevice, CopyDirection::DeviceToHost),
        ::testing::Values(true),
        ::testing::Values(std::make_pair(Engine::Ccs0, Engine::Ccs1),
                          std::make_pair(Engine::Bcs0, Engine::Bcs1),
                          std::make_pair(Engine::Ccs0, Engine::Bcs0),
                          std::make_pair(Engine::Bcs0, Engine::Ccs0)),
        ::testing::Values(false),
        ::testing::Values(HostPlacement::PerDeviceContext, HostPlacement::SharedContext),
        ::testing::Values(true)));

INSTANTIATE_TEST_SUITE_P(
    UsmHostCopyAllDevicesKernelTest,
    UsmHostCopyAllDevicesTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values("1111"),
        ::testing::Values(0, 1, 2, 3),
        ::testing::Values(128 * megaByte),
        ::testing::Values(CopyDirection::HostToDevice, CopyDirection::DeviceToHost),
        ::testing::Values(false),
        ::testing::Values(std::make_pair(Engine::Ccs0, Engine::Ccs0)),
        ::testing::Values(true),
        ::testing::Values(HostPlacement::PerDeviceContext, HostPlacement::SharedContext),
        ::testing::Values(true)));

INSTANTIATE_TEST_SUITE_P(
    UsmHostCopyAllDevicesKernelBidirectionalH2DTest,
    UsmHostCopyAllDevicesTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values("1111"),
        ::testing::Values(0, 1, 2, 3),
        ::testing::Values(128 * megaByte),
        ::testing::Values(CopyDirection::HostToDevice),
        ::testing::Values(true),
        ::testing::Values(std::make_pair(Engine::Ccs0, Engine::Ccs1),
                          std::make_pair(Engine::Ccs0, Engine::Bcs0)),
        ::testing::Values(true),
        ::testing::Values(HostPlacement::PerDeviceContext, HostPlacement::SharedContext),
        ::testing::Values(true)));

INSTANTIATE_TEST_SUITE_P(
    UsmHostCopyAllDevicesKernelBidirectionalD2HTest,
    UsmHostCopyAllDevicesTest,
    ::testing::Combine(
        ::testing::Values(Api::L0),
        ::testing::Values("1111"),
        ::testing::Values(0, 1, 2, 3),
        ::testing::Values(128 * megaByte),
        ::testing::Values(CopyDirection::DeviceToHost),
        ::testing::Values(true),
        ::testing::Values(std::make_pair(Engine::Ccs1, Engine::Ccs0),
                          std::make_pair(Engine::Bcs0, Engine::Ccs0)),
        ::testing::Values(true),
        ::testing::Values(HostPlacement::PerDeviceContext, HostPlacement::SharedContext),
        ::testing::Values(true)));
