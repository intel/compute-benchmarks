/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/utility/cpu_topology.h"
#include "framework/utility/numa_helper.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sched.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <utility>

namespace NumaHelper {

namespace {
constexpr uint32_t maxCpuCount = CPU_SETSIZE;
constexpr uint32_t maxNodeCount = 1024u;
constexpr size_t hugePageSize = 2u * 1024u * 1024u;
constexpr int mpolBind = 2;
constexpr unsigned long bitsPerNodeMaskWord = 8u * sizeof(unsigned long);

bool getCurrentAffinity(std::vector<uint32_t> &outCpus, std::string &errorMessage) {
    cpu_set_t affinity;
    CPU_ZERO(&affinity);
    if (sched_getaffinity(0, sizeof(affinity), &affinity) != 0) {
        errorMessage = std::string("sched_getaffinity failed with errno=") + std::strerror(errno);
        return false;
    }

    outCpus.clear();
    for (uint32_t cpu = 0u; cpu < maxCpuCount; cpu++) {
        if (CPU_ISSET(cpu, &affinity)) {
            outCpus.push_back(cpu);
        }
    }
    return true;
}

bool setAffinity(const std::vector<uint32_t> &cpus, std::string &errorMessage) {
    cpu_set_t affinity;
    CPU_ZERO(&affinity);
    for (const uint32_t cpu : cpus) {
        CPU_SET(cpu, &affinity);
    }
    if (sched_setaffinity(0, sizeof(affinity), &affinity) != 0) {
        errorMessage = std::string("sched_setaffinity failed with errno=") + std::strerror(errno);
        return false;
    }
    return true;
}

const std::vector<uint32_t> &getAffinityBeforeFirstPin() {
    static const std::vector<uint32_t> cpus = []() {
        std::vector<uint32_t> result{};
        std::string errorMessage{};
        getCurrentAffinity(result, errorMessage);
        return result;
    }();
    return cpus;
}

size_t alignUp(size_t value, size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

std::optional<uint32_t> getNodeOfPage(void *page) {
    void *pages[1] = {page};
    int status[1] = {-1};
    if (syscall(SYS_move_pages, 0, 1ul, pages, nullptr, status, 0) != 0 || status[0] < 0) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(status[0]);
}
} // namespace

std::optional<uint32_t> getNodeOfPciDevice(uint32_t domain, uint32_t bus, uint32_t device, uint32_t function) {
    char pciAddress[32]{};
    std::snprintf(pciAddress, sizeof(pciAddress), "%04x:%02x:%02x.%x", domain, bus, device, function);

    std::ifstream nodeFile(std::string("/sys/bus/pci/devices/") + pciAddress + "/numa_node");
    int node = -1;
    if (!(nodeFile >> node) || node < 0) {
        return std::nullopt;
    }
    return static_cast<uint32_t>(node);
}

bool isNodeOnline(uint32_t node) {
    std::ifstream onlineFile("/sys/devices/system/node/online");
    std::string onlineList{};
    std::vector<uint32_t> onlineNodes{};
    if (!std::getline(onlineFile, onlineList) || !parseCpuList(onlineList, maxNodeCount, onlineNodes)) {
        return false;
    }
    return std::find(onlineNodes.begin(), onlineNodes.end(), node) != onlineNodes.end();
}

std::vector<uint32_t> getCpusOfNode(uint32_t node) {
    std::ifstream cpuListFile("/sys/devices/system/node/node" + std::to_string(node) + "/cpulist");
    std::string cpuList{};
    std::vector<uint32_t> cpus{};
    if (!std::getline(cpuListFile, cpuList) || !parseCpuList(cpuList, maxCpuCount, cpus)) {
        return {};
    }
    return cpus;
}

ScopedCpuAffinity::ScopedCpuAffinity(const std::vector<uint32_t> &cpus) {
    const std::vector<uint32_t> &allowedCpus = getAffinityBeforeFirstPin();
    if (!getCurrentAffinity(this->previousCpus, this->errorMessage)) {
        return;
    }

    std::vector<uint32_t> availableCpus{};
    for (const uint32_t cpu : cpus) {
        if (std::binary_search(allowedCpus.begin(), allowedCpus.end(), cpu)) {
            availableCpus.push_back(cpu);
        }
    }
    if (availableCpus.empty()) {
        this->errorMessage = "none of the requested CPUs is available to this process";
        return;
    }

    if (setAffinity(availableCpus, this->errorMessage)) {
        this->pinnedCpus = std::move(availableCpus);
    }
}

ScopedCpuAffinity::~ScopedCpuAffinity() {
    if (!this->isPinned()) {
        return;
    }
    std::string restoreErrorMessage{};
    if (!setAffinity(this->previousCpus, restoreErrorMessage)) {
        std::cerr << "failed to restore CPU affinity: " << restoreErrorMessage << std::endl;
    }
}

NodeMemory::NodeMemory(size_t size, uint32_t node) {
    if (size == 0) {
        this->errorMessage = "the allocation is empty";
        return;
    }
    const size_t pageSize = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    const size_t alignment = size >= hugePageSize ? hugePageSize : pageSize;
    const size_t length = alignUp(size, alignment);
    const size_t reservedLength = length + alignment - pageSize;

    void *reserved = mmap(nullptr, reservedLength, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (reserved == MAP_FAILED) {
        this->errorMessage = std::string("mmap failed with errno=") + std::strerror(errno);
        return;
    }
    const uintptr_t reservedBegin = reinterpret_cast<uintptr_t>(reserved);
    const uintptr_t begin = alignUp(reservedBegin, alignment);
    const uintptr_t end = begin + length;
    if (begin > reservedBegin) {
        munmap(reserved, begin - reservedBegin);
    }
    if (reservedBegin + reservedLength > end) {
        munmap(reinterpret_cast<void *>(end), reservedBegin + reservedLength - end);
    }
    this->memory = reinterpret_cast<void *>(begin);
    this->mappedSize = length;

    if (alignment == hugePageSize) {
        madvise(this->memory, length, MADV_HUGEPAGE);
    }

    std::vector<unsigned long> nodeMask(node / bitsPerNodeMaskWord + 1, 0ul);
    nodeMask[node / bitsPerNodeMaskWord] = 1ul << (node % bitsPerNodeMaskWord);
    // The kernel reads one bit less than maxnode (get_nodes() in mm/mempolicy.c).
    const unsigned long maxNode = nodeMask.size() * bitsPerNodeMaskWord + 1;
    if (syscall(SYS_mbind, this->memory, length, mpolBind, nodeMask.data(), maxNode, 0u) != 0) {
        this->errorMessage = std::string("mbind failed with errno=") + std::strerror(errno);
        return;
    }

    volatile uint8_t *bytes = static_cast<volatile uint8_t *>(this->memory);
    for (size_t offset = 0; offset < length; offset += pageSize) {
        bytes[offset] = 0;
    }

    for (uint8_t *page : {static_cast<uint8_t *>(this->memory), static_cast<uint8_t *>(this->memory) + length - pageSize}) {
        const std::optional<uint32_t> pageNode = getNodeOfPage(page);
        if (pageNode != node) {
            this->errorMessage = "the pages landed on node " + (pageNode.has_value() ? std::to_string(*pageNode) : std::string("unknown")) +
                                 " instead of node " + std::to_string(node);
            return;
        }
    }
}

NodeMemory::~NodeMemory() {
    if (this->memory != nullptr) {
        munmap(this->memory, this->mappedSize);
    }
}

} // namespace NumaHelper
