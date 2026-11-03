/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/utility/usm_helper.h"

#include "framework/utility/aligned_allocator.h"

namespace L0::UsmHelper {

ze_result_t allocate(UsmMemoryPlacement placement, LevelZero &levelZero, size_t size, void **buffer) {
    const ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    switch (placement) {
    case UsmMemoryPlacement::Device:
        return zeMemAllocDevice(levelZero.context, &deviceAllocDesc, size, 0, levelZero.device, buffer);
    case UsmMemoryPlacement::Host:
        return zeMemAllocHost(levelZero.context, &hostAllocDesc, size, 0, buffer);
    case UsmMemoryPlacement::Shared:
        return zeMemAllocShared(levelZero.context, &deviceAllocDesc, &hostAllocDesc, size, 0, levelZero.device, buffer);
    case UsmMemoryPlacement::NonUsm:
        *buffer = malloc(size);
        return ZE_RESULT_SUCCESS;
    case UsmMemoryPlacement::NonUsm4KBAligned:
        *buffer = Allocator::alloc4KBAligned(size);
        return ZE_RESULT_SUCCESS;
    case UsmMemoryPlacement::NonUsm2MBAligned: {
        *buffer = Allocator::alloc2MBAligned(size);
        return ZE_RESULT_SUCCESS;
    }
    case UsmMemoryPlacement::NonUsmMisaligned: {
        *buffer = Allocator::allocMisaligned(size, misalignedOffset);
        return ZE_RESULT_SUCCESS;
    }
    case UsmMemoryPlacement::NonUsmImportedMisaligned:
        *buffer = Allocator::allocMisaligned(size, misalignedOffset);
        break;
    case UsmMemoryPlacement::NonUsmImported4KBAligned:
        *buffer = Allocator::alloc4KBAligned(size);
        break;
    case UsmMemoryPlacement::NonUsmImported2MBAligned:
        *buffer = Allocator::alloc2MBAligned(size);
        break;
    default:
        FATAL_ERROR("Unknown placement");
    }
    if (requiresImport(placement)) {
        return levelZero.importHostPointer.importExternalPointer(levelZero.driver, *buffer, size);
    }
    return ZE_RESULT_ERROR_UNKNOWN;
}

ze_result_t allocate(UsmRuntimeMemoryPlacement runtimePlacement, LevelZero &levelZero, size_t size, void **buffer) {
    UsmMemoryPlacement placement{};
    switch (runtimePlacement) {
    case UsmRuntimeMemoryPlacement::Device:
        placement = UsmMemoryPlacement::Device;
        break;
    case UsmRuntimeMemoryPlacement::Host:
        placement = UsmMemoryPlacement::Host;
        break;
    case UsmRuntimeMemoryPlacement::Shared:
        placement = UsmMemoryPlacement::Shared;
        break;
    default:
        FATAL_ERROR("Unknown placement");
    }
    return allocate(placement, levelZero, size, buffer);
}

ze_result_t allocate(UsmRuntimeMemoryPlacement runtimePlacement, LevelZero &levelZero, ze_device_handle_t device, size_t size, void **buffer) {
    return allocate(runtimePlacement, levelZero.context, device, size, buffer);
}

ze_result_t allocate(UsmRuntimeMemoryPlacement runtimePlacement, ze_context_handle_t context, ze_device_handle_t device, size_t size, void **buffer) {
    const ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    switch (runtimePlacement) {
    case UsmRuntimeMemoryPlacement::Device:
        return zeMemAllocDevice(context, &deviceAllocDesc, size, 0, device, buffer);
    case UsmRuntimeMemoryPlacement::Host:
        return zeMemAllocHost(context, &hostAllocDesc, size, 0, buffer);
    case UsmRuntimeMemoryPlacement::Shared:
        return zeMemAllocShared(context, &deviceAllocDesc, &hostAllocDesc, size, 0, device, buffer);
    default:
        FATAL_ERROR("Unknown placement");
    }
}

ze_result_t allocateIpcExportable(UsmMemoryPlacement placement, LevelZero &levelZero, ze_device_handle_t device, size_t size, void **buffer) {
    ze_ipc_mem_handle_type_ext_desc_t ipcHandleTypeDesc{ZE_STRUCTURE_TYPE_IPC_MEM_HANDLE_TYPE_EXT_DESC};
    ipcHandleTypeDesc.typeFlags = ZE_IPC_MEM_HANDLE_TYPE_FLAG_DEFAULT;
    ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};

    const auto allocateWithExtension = [&](void *extension) {
        switch (placement) {
        case UsmMemoryPlacement::Device:
            deviceAllocDesc.pNext = extension;
            return zeMemAllocDevice(levelZero.context, &deviceAllocDesc, size, 0, device, buffer);
        case UsmMemoryPlacement::Host:
            hostAllocDesc.pNext = extension;
            return zeMemAllocHost(levelZero.context, &hostAllocDesc, size, 0, buffer);
        default:
            FATAL_ERROR("Placement does not support IPC memory handles");
        }
    };

    const ze_result_t result = allocateWithExtension(&ipcHandleTypeDesc);
    if (result != ZE_RESULT_ERROR_UNSUPPORTED_ENUMERATION) {
        return result;
    }
    return allocateWithExtension(nullptr);
}

static ze_result_t isIpcHandleOpenable(LevelZero &levelZero, ze_device_handle_t device, const ze_ipc_mem_handle_t &ipcHandle, bool &outOpenable) {
    void *openedBuffer = nullptr;
    const ze_result_t openResult = zeMemOpenIpcHandle(levelZero.context, device, ipcHandle, 0, &openedBuffer);
    outOpenable = (openResult == ZE_RESULT_SUCCESS);
    if (openResult == ZE_RESULT_SUCCESS) {
        return zeMemCloseIpcHandle(levelZero.context, openedBuffer);
    }
    return (openResult == ZE_RESULT_ERROR_INVALID_ARGUMENT) ? ZE_RESULT_SUCCESS : openResult;
}

ze_result_t isIpcExportSupported(UsmMemoryPlacement placement, LevelZero &levelZero, ze_device_handle_t device, bool &outSupported) {
    void *buffer = nullptr;
    ZE_RESULT_SUCCESS_OR_RETURN(allocateIpcExportable(placement, levelZero, device, sizeof(uint32_t), &buffer));

    ze_ipc_mem_handle_t ipcHandle = {};
    ze_result_t result = zeMemGetIpcHandle(levelZero.context, buffer, &ipcHandle);
    outSupported = false;
    if (result == ZE_RESULT_SUCCESS) {
        // Some drivers return a handle for memory they cannot export, and opening it fails.
        result = isIpcHandleOpenable(levelZero, device, ipcHandle, outSupported);
        const ze_result_t putResult = zeMemPutIpcHandle(levelZero.context, ipcHandle);
        result = (result != ZE_RESULT_SUCCESS) ? result : putResult;
    } else if (result == ZE_RESULT_ERROR_UNSUPPORTED_FEATURE) {
        result = ZE_RESULT_SUCCESS;
    }

    const ze_result_t deallocateResult = deallocate(placement, levelZero, buffer);
    return (result != ZE_RESULT_SUCCESS) ? result : deallocateResult;
}

ze_result_t deallocate(UsmMemoryPlacement placement, LevelZero &levelZero, void *buffer) {
    ze_result_t ret = ZE_RESULT_SUCCESS;
    if (requiresImport(placement)) {
        ret = levelZero.importHostPointer.releaseExternalPointer(levelZero.driver, buffer);
    }
    switch (placement) {
    case UsmMemoryPlacement::Device:
    case UsmMemoryPlacement::Host:
    case UsmMemoryPlacement::Shared:
        return zeMemFree(levelZero.context, buffer);
    case UsmMemoryPlacement::NonUsm:
        free(buffer);
        return ret;
    case UsmMemoryPlacement::NonUsm4KBAligned:
    case UsmMemoryPlacement::NonUsm2MBAligned:
    case UsmMemoryPlacement::NonUsmImported4KBAligned:
    case UsmMemoryPlacement::NonUsmImported2MBAligned:
        Allocator::alignedFree(buffer);
        return ret;
    case UsmMemoryPlacement::NonUsmMisaligned:
    case UsmMemoryPlacement::NonUsmImportedMisaligned:
        Allocator::misalignedFree(buffer, misalignedOffset);
        return ret;
    default:
        FATAL_ERROR("Unknown placement");
    }
}

ze_result_t allocate(DeviceSelection placement, LevelZero &levelzero, size_t size, void **outBuffer) {
    const DeviceSelection gpuDevice = DeviceSelectionHelper::withoutHost(placement);
    const auto gpuDevicesCount = DeviceSelectionHelper::getDevicesCount(gpuDevice);
    FATAL_ERROR_IF(gpuDevicesCount > 1, "USM allocations can have 0 or 1 gpu device");

    const bool hasDevice = gpuDevicesCount == 1;
    const bool hasHost = DeviceSelectionHelper::hasDevice(placement, DeviceSelection::Host);

    const ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};

    if (hasDevice && hasHost) {
        return zeMemAllocShared(levelzero.context, &deviceAllocDesc, &hostAllocDesc, size, 0, levelzero.getDevice(gpuDevice), outBuffer);
    }

    if (hasDevice) {
        return zeMemAllocDevice(levelzero.context, &deviceAllocDesc, size, 0, levelzero.getDevice(gpuDevice), outBuffer);
    }

    if (hasHost) {
        return zeMemAllocHost(levelzero.context, &hostAllocDesc, size, 0, outBuffer);
    }

    FATAL_ERROR("USM allocations need at least one storage location");
}

} // namespace L0::UsmHelper
