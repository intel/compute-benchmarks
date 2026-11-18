/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/configuration.h"
#include "framework/l0/levelzero.h"
#include "framework/l0/utility/buffer_contents_helper_l0.h"
#include "framework/l0/utility/device_numa_helper_l0.h"
#include "framework/l0/utility/kernel_helper_l0.h"
#include "framework/l0/utility/queue_families_helper.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/usm_host_copy_all_devices.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace L0;

namespace {
constexpr uint32_t kernelPipeDepth = 12u;

struct HostCopy {
    ze_command_queue_desc_t queueDesc{};
    ze_command_list_handle_t cmdList{};
    DeviceNumaHelper::HostBuffer hostBuffer{};
    void *deviceBuffer{};
    size_t size = 0;
    uint32_t repeats = 1;
    ze_event_handle_t completionEvent{};
};

struct HostCopyDevice {
    size_t rootDeviceIndex = 0;
    ze_device_handle_t device{};
    ze_context_handle_t context{};
    ze_event_pool_handle_t eventPool{};
    ze_event_handle_t gateEvent{};
    HostCopy measuredDirectionCopy{};
    HostCopy otherDirectionCopy{};
    ze_module_handle_t module{};
    ze_kernel_handle_t kernel{};
    ze_group_count_t kernelGroupCount{};
};

TestResult allocateCopyBuffers(LevelZero &levelzero, const HostCopyDevice &device, HostCopy &copy, bool hostToDevice) {
    if (const TestResult result = DeviceNumaHelper::allocateHostBuffer(levelzero, device.context, copy.size, copy.hostBuffer); result != TestResult::Success) {
        return result;
    }
    const ze_device_mem_alloc_desc_t deviceDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(device.context, &deviceDesc, copy.size, 0u, device.device, &copy.deviceBuffer));
    if (hostToDevice) {
        BufferContentsHelper::fill(static_cast<uint8_t *>(copy.hostBuffer.pointer), copy.size, BufferContents::Random);
    } else {
        ASSERT_ZE_RESULT_SUCCESS(BufferContentsHelperL0::fillBuffer(device.device, device.context, nullptr, 0, copy.deviceBuffer, copy.size, BufferContents::Random, true));
    }
    return TestResult::Success;
}

TestResult setKernelArguments(HostCopyDevice &device, bool hostToDevice) {
    HostCopy &copy = device.measuredDirectionCopy;
    const uint32_t copyElementCount = static_cast<uint32_t>(copy.size / hostCopyKernelElementSize);
    uint32_t groupSizeX{}, groupSizeY{}, groupSizeZ{};
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSuggestGroupSize(device.kernel, copyElementCount, 1u, 1u, &groupSizeX, &groupSizeY, &groupSizeZ));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetGroupSize(device.kernel, groupSizeX, 1u, 1u));
    const uint32_t groupCount = std::max(1u, copyElementCount / kernelPipeDepth / groupSizeX);
    device.kernelGroupCount = {groupCount, 1u, 1u};

    void *source = hostToDevice ? copy.hostBuffer.pointer : copy.deviceBuffer;
    void *destination = hostToDevice ? copy.deviceBuffer : copy.hostBuffer.pointer;
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(device.kernel, 0, sizeof(source), &source));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(device.kernel, 1, sizeof(destination), &destination));
    ASSERT_ZE_RESULT_SUCCESS(zeKernelSetArgumentValue(device.kernel, 2, sizeof(copyElementCount), &copyElementCount));
    return TestResult::Success;
}

TestResult doubleCopyRepeats(HostCopy &copy, size_t &totalBytes) {
    if (2 * copy.repeats > maxCompetingCopyRepeats) {
        std::cerr << "UsmHostCopyAllDevices: a copy still ends before the measured copy when repeated " << maxCompetingCopyRepeats << " times\n";
        return TestResult::Error;
    }
    totalBytes += copy.size * copy.repeats;
    copy.repeats *= 2;
    return TestResult::Success;
}

TestResult appendCopy(const HostCopyDevice &device, const HostCopy &copy, bool hostToDevice, bool useKernel, ze_event_handle_t gateEvent) {
    void *destination = hostToDevice ? copy.deviceBuffer : copy.hostBuffer.pointer;
    const void *source = hostToDevice ? copy.hostBuffer.pointer : copy.deviceBuffer;
    for (uint32_t repeat = 0; repeat < copy.repeats; repeat++) {
        ze_event_handle_t signalEvent = repeat + 1 == copy.repeats ? copy.completionEvent : nullptr;
        const uint32_t waitEventCount = repeat == 0 ? 1u : 0u;
        ze_event_handle_t *waitEvents = repeat == 0 ? &gateEvent : nullptr;
        if (useKernel) {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendLaunchKernel(copy.cmdList, device.kernel, &device.kernelGroupCount, signalEvent, waitEventCount, waitEvents));
        } else {
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListAppendMemoryCopy(copy.cmdList, destination, source, copy.size, signalEvent, waitEventCount, waitEvents));
        }
    }
    return TestResult::Success;
}

TestResult createDeviceResources(LevelZero &levelzero, const UsmHostCopyAllDevicesArguments &arguments, bool contextPerDevice, std::vector<HostCopyDevice> &devices, size_t &totalBytes) {
    const bool hostToDevice = arguments.measuredDirection == CopyDirection::HostToDevice;
    for (HostCopyDevice &device : devices) {
        device.context = contextPerDevice ? levelzero.createContext(ContextProperties::create().setRootDeviceOnly(device.rootDeviceIndex)) : levelzero.context;
        if (device.context == nullptr) {
            return TestResult::Error;
        }
        const bool isMeasured = device.rootDeviceIndex == arguments.measuredDevice;

        ze_event_pool_desc_t eventPoolDesc{ZE_STRUCTURE_TYPE_EVENT_POOL_DESC};
        eventPoolDesc.flags = ZE_EVENT_POOL_FLAG_HOST_VISIBLE | ZE_EVENT_POOL_FLAG_KERNEL_TIMESTAMP;
        eventPoolDesc.count = 3u;
        ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(device.context, &eventPoolDesc, 1, &device.device, &device.eventPool));
        ze_event_desc_t eventDesc{ZE_STRUCTURE_TYPE_EVENT_DESC};
        eventDesc.signal = ZE_EVENT_SCOPE_FLAG_HOST;
        eventDesc.wait = ZE_EVENT_SCOPE_FLAG_HOST;
        eventDesc.index = 0u;
        ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(device.eventPool, &eventDesc, &device.measuredDirectionCopy.completionEvent));
        eventDesc.index = 1u;
        ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(device.eventPool, &eventDesc, &device.otherDirectionCopy.completionEvent));
        eventDesc.index = 2u;
        eventDesc.wait = ZE_EVENT_SCOPE_FLAG_DEVICE;
        ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(device.eventPool, &eventDesc, &device.gateEvent));

        HostCopy &measuredDirectionCopy = device.measuredDirectionCopy;
        measuredDirectionCopy.size = isMeasured ? static_cast<size_t>(arguments.size) : competingCopySizeFactor * arguments.size;
        if (!isMeasured) {
            measuredDirectionCopy.queueDesc.flags |= ZE_COMMAND_QUEUE_FLAG_IN_ORDER;
        }
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(device.context, device.device, &measuredDirectionCopy.queueDesc, &measuredDirectionCopy.cmdList));
        if (const TestResult result = allocateCopyBuffers(levelzero, device, measuredDirectionCopy, hostToDevice); result != TestResult::Success) {
            return result;
        }
        totalBytes += measuredDirectionCopy.size;

        if (arguments.bidirectional) {
            HostCopy &otherDirectionCopy = device.otherDirectionCopy;
            otherDirectionCopy.size = competingCopySizeFactor * arguments.size;
            otherDirectionCopy.queueDesc.flags |= ZE_COMMAND_QUEUE_FLAG_IN_ORDER;
            ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreateImmediate(device.context, device.device, &otherDirectionCopy.queueDesc, &otherDirectionCopy.cmdList));
            if (const TestResult result = allocateCopyBuffers(levelzero, device, otherDirectionCopy, !hostToDevice); result != TestResult::Success) {
                return result;
            }
            totalBytes += otherDirectionCopy.size;
        }

        if (arguments.useKernel) {
            std::string kernelBuildFlags = "-DPIPE_DEPTH=" + std::to_string(kernelPipeDepth);
            if (measuredDirectionCopy.size >= PeerCopyArguments::statelessBufferSize) {
                kernelBuildFlags += " -ze-opt-greater-than-4GB-buffer-required";
            }
            if (const TestResult result = KernelHelper::loadKernel(device.context, device.device, "p2p_benchmark_host_copy.cl", "host_copy", &device.kernel, &device.module, kernelBuildFlags.c_str(), 0);
                result != TestResult::Success) {
                return result;
            }
            if (const TestResult result = setKernelArguments(device, hostToDevice); result != TestResult::Success) {
                return result;
            }
        }
    }
    return TestResult::Success;
}

TestResult destroyDeviceResources(std::vector<HostCopyDevice> &devices, bool contextPerDevice) {
    for (HostCopyDevice &device : devices) {
        if (device.gateEvent != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostSignal(device.gateEvent));
        }
    }
    for (HostCopyDevice &device : devices) {
        for (HostCopy *copy : {&device.measuredDirectionCopy, &device.otherDirectionCopy}) {
            if (copy->cmdList != nullptr) {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListHostSynchronize(copy->cmdList, std::numeric_limits<uint64_t>::max()));
            }
        }
    }
    for (HostCopyDevice &device : devices) {
        if (device.kernel != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeKernelDestroy(device.kernel));
            device.kernel = nullptr;
        }
        if (device.module != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeModuleDestroy(device.module));
            device.module = nullptr;
        }
        for (HostCopy *copy : {&device.measuredDirectionCopy, &device.otherDirectionCopy}) {
            if (copy->cmdList != nullptr) {
                ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(copy->cmdList));
                copy->cmdList = nullptr;
            }
            ASSERT_ZE_RESULT_SUCCESS(DeviceNumaHelper::freeHostBuffer(copy->hostBuffer));
            if (copy->deviceBuffer != nullptr) {
                ASSERT_ZE_RESULT_SUCCESS(zeMemFree(device.context, copy->deviceBuffer));
                copy->deviceBuffer = nullptr;
            }
            if (copy->completionEvent != nullptr) {
                ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(copy->completionEvent));
                copy->completionEvent = nullptr;
            }
        }
        if (device.gateEvent != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(device.gateEvent));
            device.gateEvent = nullptr;
        }
        if (device.eventPool != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(device.eventPool));
            device.eventPool = nullptr;
        }
        if (contextPerDevice && device.context != nullptr) {
            ASSERT_ZE_RESULT_SUCCESS(zeContextDestroy(device.context));
            device.context = nullptr;
        }
    }
    return TestResult::Success;
}

struct DeviceResourcesGuard {
    std::vector<HostCopyDevice> &devices;
    const bool contextPerDevice;
    ~DeviceResourcesGuard() {
        destroyDeviceResources(this->devices, this->contextPerDevice);
    }
};

} // namespace

static TestResult run(const UsmHostCopyAllDevicesArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::GigabytesPerSecond, arguments.useEvents ? MeasurementType::Gpu : MeasurementType::Cpu);
    const MeasurementFields totalTypeSelector(MeasurementUnit::GigabytesPerSecond, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    if (arguments.hostPlacement == HostPlacement::SharedContext && Configuration::get().numaNode.getNode().has_value()) {
        return TestResult::ApiNotCapable;
    }

    const bool contextPerDevice = arguments.hostPlacement == HostPlacement::PerDeviceContext;
    ContextProperties contextProperties = ContextProperties::create();
    if (contextPerDevice) {
        contextProperties.disable();
    }
    LevelZero levelzero(QueueProperties::create().disable(), contextProperties);

    const std::vector<size_t> rootDeviceIndices = arguments.devices.getEnabledBits();
    if (rootDeviceIndices.back() >= levelzero.rootDevices.size()) {
        return TestResult::DeviceNotCapable;
    }
    if (!DeviceNumaHelper::isHostBufferSupported(levelzero)) {
        return TestResult::DriverFunctionNotFound;
    }

    const auto numaNodeAffinity = DeviceNumaHelper::pinToNumaNodeIfRequested(levelzero.rootDevices[arguments.measuredDevice]);

    const bool hostToDevice = arguments.measuredDirection == CopyDirection::HostToDevice;
    const Engine otherEngine = hostToDevice ? static_cast<Engine>(arguments.d2hEngine) : static_cast<Engine>(arguments.h2dEngine);

    std::vector<HostCopyDevice> devices(rootDeviceIndices.size());
    const DeviceResourcesGuard devicesGuard{devices, contextPerDevice};
    HostCopyDevice *measuredDevice = nullptr;
    for (size_t deviceIndex = 0; deviceIndex < devices.size(); deviceIndex++) {
        HostCopyDevice &device = devices[deviceIndex];
        device.rootDeviceIndex = rootDeviceIndices[deviceIndex];
        device.device = levelzero.rootDevices[device.rootDeviceIndex];
        if (device.rootDeviceIndex == arguments.measuredDevice) {
            measuredDevice = &device;
        }

        const auto measuredQueueDesc = QueueFamiliesHelper::getPropertiesForSelectingEngine(device.device, arguments.getMeasuredEngine());
        const auto otherQueueDesc = QueueFamiliesHelper::getPropertiesForSelectingEngine(device.device, otherEngine);
        if (measuredQueueDesc == nullptr || (arguments.bidirectional && otherQueueDesc == nullptr)) {
            return TestResult::DeviceNotCapable;
        }
        device.measuredDirectionCopy.queueDesc = measuredQueueDesc->desc;
        if (arguments.bidirectional) {
            device.otherDirectionCopy.queueDesc = otherQueueDesc->desc;
        }
    }

    size_t totalBytes = 0;
    if (const TestResult result = createDeviceResources(levelzero, arguments, contextPerDevice, devices, totalBytes); result != TestResult::Success) {
        return result;
    }

    std::vector<HostCopy *> competingCopies;
    for (HostCopyDevice &device : devices) {
        if (&device != measuredDevice) {
            competingCopies.push_back(&device.measuredDirectionCopy);
        }
        if (arguments.bidirectional) {
            competingCopies.push_back(&device.otherDirectionCopy);
        }
    }

    const std::string measuredLabel = hostToDevice ? "H2D" : "D2H";
    Timer measuredTimer;
    Timer totalTimer;
    std::vector<HostCopy *> endedCopies;
    for (auto i = 0u; i < arguments.iterations;) {
        for (HostCopyDevice &device : devices) {
            if (const TestResult result = appendCopy(device, device.measuredDirectionCopy, hostToDevice, arguments.useKernel, device.gateEvent); result != TestResult::Success) {
                return result;
            }
            if (arguments.bidirectional) {
                if (const TestResult result = appendCopy(device, device.otherDirectionCopy, !hostToDevice, false, device.gateEvent); result != TestResult::Success) {
                    return result;
                }
            }
        }

        totalTimer.measureStart();
        for (HostCopyDevice &device : devices) {
            if (&device != measuredDevice) {
                ASSERT_ZE_RESULT_SUCCESS(zeEventHostSignal(device.gateEvent));
            }
        }
        measuredTimer.measureStart();
        ASSERT_ZE_RESULT_SUCCESS(zeEventHostSignal(measuredDevice->gateEvent));
        ASSERT_ZE_RESULT_SUCCESS(zeEventHostSynchronize(measuredDevice->measuredDirectionCopy.completionEvent, std::numeric_limits<uint64_t>::max()));
        measuredTimer.measureEnd();
        endedCopies.clear();
        for (HostCopy *competingCopy : competingCopies) {
            const ze_result_t status = zeEventQueryStatus(competingCopy->completionEvent);
            if (status == ZE_RESULT_SUCCESS) {
                endedCopies.push_back(competingCopy);
            } else if (status != ZE_RESULT_NOT_READY) {
                ASSERT_ZE_RESULT_SUCCESS(status);
            }
        }
        for (HostCopyDevice &device : devices) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostSynchronize(device.measuredDirectionCopy.completionEvent, std::numeric_limits<uint64_t>::max()));
            if (arguments.bidirectional) {
                ASSERT_ZE_RESULT_SUCCESS(zeEventHostSynchronize(device.otherDirectionCopy.completionEvent, std::numeric_limits<uint64_t>::max()));
            }
        }
        totalTimer.measureEnd();

        if (endedCopies.empty()) {
            if (arguments.useEvents) {
                ze_kernel_timestamp_result_t timestamp{};
                ASSERT_ZE_RESULT_SUCCESS(zeEventQueryKernelTimestamp(measuredDevice->measuredDirectionCopy.completionEvent, &timestamp));
                statistics.pushValue(levelzero.getAbsoluteKernelExecutionTime(timestamp.global, measuredDevice->device), arguments.size, typeSelector.getUnit(), typeSelector.getType(), measuredLabel);
            } else {
                statistics.pushValue(measuredTimer.get(), arguments.size, typeSelector.getUnit(), typeSelector.getType(), measuredLabel);
            }
            statistics.pushValue(totalTimer.get(), totalBytes, totalTypeSelector.getUnit(), totalTypeSelector.getType(), "Total");
            i++;
        }

        for (HostCopyDevice &device : devices) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(device.gateEvent));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(device.measuredDirectionCopy.completionEvent));
            ASSERT_ZE_RESULT_SUCCESS(zeEventHostReset(device.otherDirectionCopy.completionEvent));
        }

        for (HostCopy *endedCopy : endedCopies) {
            if (const TestResult result = doubleCopyRepeats(*endedCopy, totalBytes); result != TestResult::Success) {
                return result;
            }
        }
    }

    return destroyDeviceResources(devices, contextPerDevice);
}

static RegisterTestCaseImplementation<UsmHostCopyAllDevices> registerTestCase(run, Api::L0);
