/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/utility/device_numa_helper_l0.h"

#include "framework/configuration.h"
#include "framework/l0/levelzero.h"
#include "framework/l0/utility/error.h"
#include "framework/test_case/test_result.h"

#include <iostream>

namespace L0::DeviceNumaHelper {

std::optional<uint32_t> getNumaNode(ze_device_handle_t device) {
    ze_pci_ext_properties_t pciProperties{ZE_STRUCTURE_TYPE_PCI_EXT_PROPERTIES};
    if (zeDevicePciGetPropertiesExt(device, &pciProperties) != ZE_RESULT_SUCCESS) {
        return std::nullopt;
    }
    const ze_pci_address_ext_t &address = pciProperties.address;
    return NumaHelper::getNodeOfPciDevice(address.domain, address.bus, address.device, address.function);
}

std::unique_ptr<NumaHelper::ScopedCpuAffinity> pinToNumaNodeIfRequested(ze_device_handle_t device) {
    if (!Configuration::get().numaNode.isAuto()) {
        return nullptr;
    }

    const std::optional<uint32_t> node = getNumaNode(device);
    const std::vector<uint32_t> cpus = node.has_value() ? NumaHelper::getCpusOfNode(*node) : std::vector<uint32_t>{};
    if (cpus.empty()) {
        static bool warned = false;
        if (!warned) {
            std::cerr << "numaNode=auto: the system does not report the NUMA node of the device or its CPUs, not pinned" << std::endl;
            warned = true;
        }
        return nullptr;
    }

    auto affinity = std::make_unique<NumaHelper::ScopedCpuAffinity>(cpus);
    if (!affinity->isPinned()) {
        static bool pinFailureWarned = false;
        if (!pinFailureWarned) {
            std::cerr << "numaNode=auto: failed to pin to the CPUs of NUMA node " << *node << ", not pinned: " << affinity->getErrorMessage() << std::endl;
            pinFailureWarned = true;
        }
        return nullptr;
    }
    return affinity;
}

bool isHostBufferSupported(LevelZero &levelzero) {
    return !Configuration::get().numaNode.getNode().has_value() || levelzero.isExtensionSupported(ZE_EXTERNAL_MEMORY_MAPPING_EXT_NAME);
}

TestResult allocateHostBuffer(LevelZero &levelzero, ze_context_handle_t context, size_t size, HostBuffer &outBuffer) {
    outBuffer.context = context;
    ze_host_mem_alloc_desc_t hostDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};

    const std::optional<uint32_t> node = Configuration::get().numaNode.getNode();
    if (!node.has_value()) {
        ASSERT_ZE_RESULT_SUCCESS(zeMemAllocHost(context, &hostDesc, size, 0u, &outBuffer.pointer));
        return TestResult::Success;
    }

    if (!isHostBufferSupported(levelzero)) {
        return TestResult::DriverFunctionNotFound;
    }
    outBuffer.nodeMemory = std::make_unique<NumaHelper::NodeMemory>(size, *node);
    if (!outBuffer.nodeMemory->isPlaced()) {
        std::cerr << "host buffer not placed on NUMA node " << *node << ": " << outBuffer.nodeMemory->getErrorMessage() << std::endl;
        outBuffer.nodeMemory.reset();
        return TestResult::DeviceNotCapable;
    }

    ze_external_memmap_sysmem_ext_desc_t memmapDesc{ZE_STRUCTURE_TYPE_EXTERNAL_MEMMAP_SYSMEM_EXT_DESC};
    memmapDesc.pSystemMemory = outBuffer.nodeMemory->get();
    memmapDesc.size = outBuffer.nodeMemory->getMappedSize();
    hostDesc.pNext = &memmapDesc;
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocHost(context, &hostDesc, outBuffer.nodeMemory->getMappedSize(), 0u, &outBuffer.pointer));
    if (outBuffer.pointer != outBuffer.nodeMemory->get()) {
        std::cerr << "zeMemAllocHost did not map the memory of NUMA node " << *node << " at its address" << std::endl;
        return TestResult::Error;
    }
    return TestResult::Success;
}

ze_result_t freeHostBuffer(HostBuffer &buffer) {
    ze_result_t result = ZE_RESULT_SUCCESS;
    if (buffer.pointer != nullptr) {
        result = zeMemFree(buffer.context, buffer.pointer);
        buffer.pointer = nullptr;
    }
    buffer.nodeMemory.reset();
    return result;
}

} // namespace L0::DeviceNumaHelper
