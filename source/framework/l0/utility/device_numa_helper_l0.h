/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/utility/numa_helper.h"

#include <level_zero/ze_api.h>
#include <memory>
#include <optional>

enum class TestResult;

namespace L0 {
struct LevelZero;
}

namespace L0::DeviceNumaHelper {

std::optional<uint32_t> getNumaNode(ze_device_handle_t device);

// Pins the calling thread to the CPUs of the NUMA node of the device with --numaNode=auto. Returns nullptr
// otherwise or when the node of the device is unknown.
std::unique_ptr<NumaHelper::ScopedCpuAffinity> pinToNumaNodeIfRequested(ze_device_handle_t device);

struct HostBuffer {
    ze_context_handle_t context{};
    void *pointer{};
    std::unique_ptr<NumaHelper::NodeMemory> nodeMemory{};
};

bool isHostBufferSupported(LevelZero &levelzero);

// With --numaNode=<node> the buffer is memory of that node mapped into the context, which the driver maps for the
// first device of the context only. Otherwise it is a plain host allocation of the context.
TestResult allocateHostBuffer(LevelZero &levelzero, ze_context_handle_t context, size_t size, HostBuffer &outBuffer);
ze_result_t freeHostBuffer(HostBuffer &buffer);

} // namespace L0::DeviceNumaHelper
