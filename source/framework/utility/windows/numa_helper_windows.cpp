/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/utility/numa_helper.h"

namespace NumaHelper {

std::optional<uint32_t> getNodeOfPciDevice(uint32_t, uint32_t, uint32_t, uint32_t) {
    return std::nullopt;
}

bool isNodeOnline(uint32_t) {
    return false;
}

std::vector<uint32_t> getCpusOfNode(uint32_t) {
    return {};
}

ScopedCpuAffinity::ScopedCpuAffinity(const std::vector<uint32_t> &) {
    this->errorMessage = "NUMA pinning is not implemented on this system";
}

ScopedCpuAffinity::~ScopedCpuAffinity() = default;

NodeMemory::NodeMemory(size_t, uint32_t) {
    this->errorMessage = "NUMA placement is not implemented on this system";
}

NodeMemory::~NodeMemory() = default;

} // namespace NumaHelper
