/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/configuration.h"
#include "framework/l0/context_properties.h"
#include "framework/l0/extension_properties.h"
#include "framework/l0/queue_properties.h"
#include "framework/l0/utility/error.h"
#include "framework/l0/utility/queue_families_helper.h"
#include "framework/utility/bit_operations_helper.h"
#include "framework/utility/error.h"
#include "framework/utility/timer.h"

#include <algorithm>
#include <cmath>
#include <level_zero/ze_api.h>
#include <level_zero/ze_stypes.h>
#include <limits>
#include <memory>
#include <ratio>

namespace NumaHelper {
class ScopedCpuAffinity;
}

#define ZE_MODULE_FORMAT_OCLC static_cast<ze_module_format_t>(3U)
#define ZE_RESULT_ERROR_INCOMPATIBLE_RESOURCE EXTENDED_ENUM(ze_result_t, 0x7fff0003)

namespace L0 {
struct ImportHostPointerExtension {
    L0ImportExternalPointer importExternalPointer = nullptr;
    L0ReleaseImportedPointer releaseExternalPointer = nullptr;
    L0GetHostPointerBaseAddress getHostPointerBaseAddress = nullptr;
};

struct GraphExtension {
    L0GraphCreate graphCreate = nullptr;
    L0CommandListBeginCaptureIntoGraph commandListBeginCaptureIntoGraph = nullptr;
    L0CommandListEndGraphCapture commandListEndGraphCapture = nullptr;
    L0CommandListInstantiateGraph commandListInstantiateGraph = nullptr;
    L0CommandListAppendGraph commandListAppendGraph = nullptr;
    L0GraphDestroy graphDestroy = nullptr;
    L0ExecutableGraphDestroy executableGraphDestroy = nullptr;
};

// Class handles regular LevelZero boilerplate code, such as querying driver handle, devices, creating contexts,
// and queues. It is configurable by the QueueProperties and ContextProperties objects, allowing to perform the
// setup in a different way than usual. Default constructor always creates both the context and the queue.
//
// LevelZero performs it's own cleanup.
struct LevelZero {
    const size_t driverIndex;
    const size_t rootDeviceIndex;
    ze_driver_handle_t driver{};              // Driver instance, always present
    ze_device_handle_t device{};              // Default device, it is not present if multiple devices were selected in ContextSelection
    ze_context_handle_t context{};            // Context, created by default, can be disabled
    ze_command_queue_handle_t commandQueue{}; // Queue, created by default, can be disabled.
    ze_command_queue_desc_t commandQueueDesc{};
    ze_device_handle_t commandQueueDevice{};
    size_t commandQueueMaxFillSize{};
    ImportHostPointerExtension importHostPointer{};
    GraphExtension graphExtension{};
    ze_api_version_t apiVersion{};
    L0MemMapDeviceMemToHost memMapDeviceMemToHost = nullptr;

    bool isCounterBasedEventsSupported() const { return apiVersion >= ZE_API_VERSION_1_15; }

    LevelZero() : LevelZero(QueueProperties::create()) {}
    LevelZero(const QueueProperties &queueProperties) : LevelZero(queueProperties, ContextProperties::create()) {}
    LevelZero(const ContextProperties &contextProperties) : LevelZero(QueueProperties::create(), contextProperties) {}
    LevelZero(const QueueProperties &queueProperties, const ContextProperties &contextProperties)
        : LevelZero(queueProperties, contextProperties, ExtensionProperties::create()) {}
    LevelZero(const QueueProperties &queueProperties, const ContextProperties &contextProperties,
              const ExtensionProperties &extensionProperties);
    LevelZero(const ExtensionProperties &extensionProperties) : LevelZero(QueueProperties::create(),
                                                                          ContextProperties::create(), extensionProperties) {}
    LevelZero(const LevelZero &) = delete;
    LevelZero &operator=(const LevelZero &) = delete;
    ~LevelZero() noexcept(false);

    size_t getSubDevicesCount() const { return subDevices.size(); }

    ze_context_handle_t createContext(const ContextProperties &contextProperties);

    // Creates queue with given properties. These methods aren't needed to be called by the user in scenarios with only one queue.
    // Queue will be created by default, unless disabled in QueueProperties. These methods allow the user to create
    // additional queues. Queues are tracked internally and will be released automatically.
    QueueFamiliesHelper::QueueDesc createQueue(const QueueProperties &queueProperties);
    ze_command_queue_handle_t createQueue(ze_device_handle_t device, ze_command_queue_desc_t desc);

    // Returns device for given DeviceSelection. Getting multiple devices at once, e.g. Tile0|Tile1 is forbidden.
    ze_device_handle_t getDevice(DeviceSelection deviceSelection) const;

    ze_driver_ipc_properties_t getIpcProperties() const {
        ze_driver_ipc_properties_t ipcProperties{ZE_STRUCTURE_TYPE_DRIVER_IPC_PROPERTIES};
        EXPECT_ZE_RESULT_SUCCESS(zeDriverGetIpcProperties(driver, &ipcProperties));
        return ipcProperties;
    }
    ze_device_properties_t getDeviceProperties() const { return getDeviceProperties(this->device); }
    ze_device_properties_t getDeviceProperties(DeviceSelection deviceSelection) const { return getDeviceProperties(getDevice(deviceSelection)); }
    ze_device_properties_t getDeviceProperties(ze_device_handle_t deviceHandle) const {
        ze_device_properties_t deviceProperties{ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES};
        EXPECT_ZE_RESULT_SUCCESS(zeDeviceGetProperties(deviceHandle, &deviceProperties));
        return deviceProperties;
    }
    ze_device_compute_properties_t getDeviceComputeProperties() const { return getDeviceComputeProperties(this->device); }
    ze_device_compute_properties_t getDeviceComputeProperties(DeviceSelection deviceSelection) const { return getDeviceComputeProperties(getDevice(deviceSelection)); }
    ze_device_compute_properties_t getDeviceComputeProperties(ze_device_handle_t deviceHandle) const {
        ze_device_compute_properties_t deviceComputeProperties{ZE_STRUCTURE_TYPE_DEVICE_COMPUTE_PROPERTIES};
        EXPECT_ZE_RESULT_SUCCESS(zeDeviceGetComputeProperties(deviceHandle, &deviceComputeProperties));
        return deviceComputeProperties;
    }

    ze_mutable_command_list_exp_properties_t getDeviceMclProperties() const { return getDeviceMclProperties(this->device); }
    ze_mutable_command_list_exp_properties_t getDeviceMclProperties(DeviceSelection deviceSelection) const { return getDeviceMclProperties(getDevice(deviceSelection)); }
    ze_mutable_command_list_exp_properties_t getDeviceMclProperties(ze_device_handle_t deviceHandle) const;

    std::vector<ze_driver_extension_properties_t>
    getExtensionProperties() {
        uint32_t count = 0;
        EXPECT_ZE_RESULT_SUCCESS(
            zeDriverGetExtensionProperties(driver, &count, nullptr));
        std::vector<ze_driver_extension_properties_t> properties(count);
        memset(properties.data(), 0,
               sizeof(ze_driver_extension_properties_t) * count);
        EXPECT_ZE_RESULT_SUCCESS(
            zeDriverGetExtensionProperties(driver, &count, properties.data()));
        return properties;
    }
    bool isExtensionSupported(const char *extensionName) {
        auto driverExtensionProperties = getExtensionProperties();
        for (auto &extension : driverExtensionProperties) {
            if (strcmp(extension.name, extensionName) == 0) {
                return true;
            }
        }
        return false;
    }
    bool isGlobalFloatAtomicsSupported() {
        return isExtensionSupported("cl_intel_global_float_atomics");
    }
    bool isInt64AtomicsSupported() {
        ze_device_module_properties_t moduleProperties{ZE_STRUCTURE_TYPE_DEVICE_MODULE_PROPERTIES};
        EXPECT_ZE_RESULT_SUCCESS(zeDeviceGetModuleProperties(this->device, &moduleProperties));
        return (moduleProperties.flags & ZE_DEVICE_MODULE_FLAG_INT64_ATOMICS) != 0;
    }
    bool isSharedSystemAllocSupported() const {
        ze_device_memory_access_properties_t memoryAccessProperties{ZE_STRUCTURE_TYPE_DEVICE_MEMORY_ACCESS_PROPERTIES};
        EXPECT_ZE_RESULT_SUCCESS(zeDeviceGetMemoryAccessProperties(this->device, &memoryAccessProperties));
        return memoryAccessProperties.sharedSystemAllocCapabilities != 0;
    }
    bool isMclExtensionAvailable(uint32_t major, uint32_t minor) const;

    uint64_t getTimerResolution(DeviceSelection deviceSelection) const { return getDeviceProperties(deviceSelection).timerResolution; }
    uint64_t getTimerResolution(ze_device_handle_t deviceHandle) const { return getDeviceProperties(deviceHandle).timerResolution; }

    uint32_t getTimestampValidBits(DeviceSelection deviceSelection) const { return getDeviceProperties(deviceSelection).timestampValidBits; }
    uint32_t getTimestampValidBits(ze_device_handle_t deviceHandle) const { return getDeviceProperties(deviceHandle).timestampValidBits; }
    uint64_t getTimestampValidBitsMask(ze_device_handle_t deviceHandle) const {
        const uint32_t validBits = this->getTimestampValidBits(deviceHandle);
        return validBits >= std::numeric_limits<uint64_t>::digits ? std::numeric_limits<uint64_t>::max() : (1ull << validBits) - 1ull;
    }

    uint32_t getKernelTimestampValidBits(DeviceSelection deviceSelection) const { return getDeviceProperties(deviceSelection).kernelTimestampValidBits; }
    uint32_t getKernelTimestampValidBits(ze_device_handle_t deviceHandle) const { return getDeviceProperties(deviceHandle).kernelTimestampValidBits; }
    uint64_t getKernelTimestampValidBitsMask(ze_device_handle_t deviceHandle) const {
        const uint32_t validBits = this->getDeviceProperties(deviceHandle).kernelTimestampValidBits;
        return validBits >= std::numeric_limits<uint64_t>::digits ? std::numeric_limits<uint64_t>::max() : (1ull << validBits) - 1ull;
    }

    std::chrono::nanoseconds getAbsoluteSubmissionTime(const uint64_t truncatedKernelStartTimestamp,
                                                       const uint64_t truncatedDeviceEnqueueTimestamp,
                                                       const uint64_t timerResolution) const {
        return this->getAbsoluteTimestampTime(truncatedDeviceEnqueueTimestamp, truncatedKernelStartTimestamp, timerResolution, this->getKernelTimestampValidBitsMask(this->device));
    }

    std::chrono::nanoseconds getAbsoluteSubmissionTime(const ze_kernel_timestamp_data_t &timestampResult,
                                                       const uint64_t deviceEnqueueTimestamp) const {
        const auto deviceProperties = getDeviceProperties(device);
        const uint32_t sharedTimestampValidBits = std::min(deviceProperties.timestampValidBits, deviceProperties.kernelTimestampValidBits);

        const auto truncatedKernelStartTimestamp = BitHelper::isolateLowerNBits(timestampResult.kernelStart, sharedTimestampValidBits);
        const auto truncatedDeviceEnqueueTimestamp = BitHelper::isolateLowerNBits(deviceEnqueueTimestamp, sharedTimestampValidBits);

        return getAbsoluteSubmissionTime(truncatedKernelStartTimestamp, truncatedDeviceEnqueueTimestamp, deviceProperties.timerResolution);
    }

    std::chrono::nanoseconds getAbsoluteTimestampTime(const uint64_t start, const uint64_t end, const uint64_t timerResolution, const uint64_t timestampValidBitMask) const {
        uint64_t result = 0;
        if (end >= start) {
            result = (end - start) * timerResolution;
        } else {
            result = ((timestampValidBitMask + 1ull) + end - start) * timerResolution;
        }
        return std::chrono::nanoseconds(result);
    }

    std::optional<std::chrono::nanoseconds> getAbsoluteTimeBetweenTwoKernels(const ze_event_handle_t &startEvent,
                                                                             const ze_event_handle_t &endEvent) const {
        const auto deviceProperties = getDeviceProperties(device);
        uint64_t timerResolution = 0;
        switch (deviceProperties.stype) {
        case ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES:
            timerResolution = deviceProperties.timerResolution;
            break;
        case ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES_1_2:
            FATAL_ERROR_IF(deviceProperties.timerResolution == 0, "Invalid timer resolution. Division by 0.");
            timerResolution = std::nano::den / deviceProperties.timerResolution;
            break;
        default:
            FATAL_ERROR("Unknown device properties structure type.");
        }

        ze_kernel_timestamp_result_t startTimestamp{};
        ze_kernel_timestamp_result_t endTimestamp{};
        if (zeEventQueryKernelTimestamp(startEvent, &startTimestamp) != ZE_RESULT_SUCCESS) {
            return std::nullopt;
        }
        if (zeEventQueryKernelTimestamp(endEvent, &endTimestamp) != ZE_RESULT_SUCCESS) {
            return std::nullopt;
        }

        const auto startKernelEnd = BitHelper::isolateLowerNBits(startTimestamp.global.kernelEnd, deviceProperties.kernelTimestampValidBits);
        const auto endKernelStart = BitHelper::isolateLowerNBits(endTimestamp.global.kernelStart, deviceProperties.kernelTimestampValidBits);
        return getAbsoluteTimestampTime(startKernelEnd, endKernelStart, timerResolution, getKernelTimestampValidBitsMask(device));
    }

    std::chrono::nanoseconds getAbsoluteKernelExecutionTime(const ze_kernel_timestamp_data_t &timestampResult) const {
        return this->getAbsoluteKernelExecutionTime(timestampResult, this->device);
    }

    std::chrono::nanoseconds getAbsoluteKernelExecutionTime(const ze_kernel_timestamp_data_t &timestampResult, ze_device_handle_t deviceHandle) const {
        const auto deviceProperties = this->getDeviceProperties(deviceHandle);
        uint64_t timerResolution = 0;

        switch (deviceProperties.stype) {
        case ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES:
            timerResolution = deviceProperties.timerResolution;
            break;
        case ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES_1_2:
            FATAL_ERROR_IF(deviceProperties.timerResolution == 0, "Invalid timer resolution. Division by 0.");
            timerResolution = std::nano::den / deviceProperties.timerResolution;
            break;
        default:
            FATAL_ERROR("Unknown device properties structure type.");
        }

        const auto kernelStart = BitHelper::isolateLowerNBits(timestampResult.kernelStart, deviceProperties.kernelTimestampValidBits);
        const auto kernelEnd = BitHelper::isolateLowerNBits(timestampResult.kernelEnd, deviceProperties.kernelTimestampValidBits);

        return this->getAbsoluteTimestampTime(kernelStart, kernelEnd, timerResolution, this->getKernelTimestampValidBitsMask(deviceHandle));
    }

    void initializeExtension(const ExtensionProperties &extensionProperties);

    void createSubDevices(bool requireSuccess, bool fakeSubDeviceAllowed);

    std::vector<ze_device_handle_t> rootDevices{};

  private:
    std::unique_ptr<NumaHelper::ScopedCpuAffinity> numaNodeAffinity{};
    ze_device_handle_t rootDevice{};
    std::vector<ze_device_handle_t> subDevices{};
    std::vector<ze_command_queue_handle_t> commandQueues{};
};
} // namespace L0
