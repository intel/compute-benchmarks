/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace NumaHelper {

std::optional<uint32_t> getNodeOfPciDevice(uint32_t domain, uint32_t bus, uint32_t device, uint32_t function);
bool isNodeOnline(uint32_t node);
std::vector<uint32_t> getCpusOfNode(uint32_t node);

// Pins the calling thread to those of the given CPUs that the process could run on before the first pin, so pins
// can be nested, and restores the previous affinity, which can span more than 64 CPUs, on destruction.
class ScopedCpuAffinity {
  public:
    explicit ScopedCpuAffinity(const std::vector<uint32_t> &cpus);
    ScopedCpuAffinity(const ScopedCpuAffinity &) = delete;
    ScopedCpuAffinity &operator=(const ScopedCpuAffinity &) = delete;
    ~ScopedCpuAffinity();

    bool isPinned() const { return !this->pinnedCpus.empty(); }
    const std::vector<uint32_t> &getPinnedCpus() const { return this->pinnedCpus; }
    const std::string &getErrorMessage() const { return this->errorMessage; }

  private:
    std::vector<uint32_t> previousCpus{};
    std::vector<uint32_t> pinnedCpus{};
    std::string errorMessage{};
};

// Anonymous memory bound to the node and faulted in there, page aligned and 2 MB aligned from 2 MB on.
class NodeMemory {
  public:
    NodeMemory(size_t size, uint32_t node);
    NodeMemory(const NodeMemory &) = delete;
    NodeMemory &operator=(const NodeMemory &) = delete;
    ~NodeMemory();

    bool isPlaced() const { return this->memory != nullptr && this->errorMessage.empty(); }
    void *get() const { return this->memory; }
    size_t getMappedSize() const { return this->mappedSize; }
    const std::string &getErrorMessage() const { return this->errorMessage; }

  private:
    void *memory = nullptr;
    size_t mappedSize = 0;
    std::string errorMessage{};
};

} // namespace NumaHelper
