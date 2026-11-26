/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "vulkan_timeline_semaphores_l0.h"

#include "framework/test_case/test_result.h"

#include <cstring>

#if defined(__linux__)
#include <dlfcn.h>
#endif

namespace {
#if defined(_WIN32)
constexpr VkExternalSemaphoreHandleTypeFlagBits exportHandleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_WIN32_BIT;
constexpr const char *exportExtensionName = VK_KHR_EXTERNAL_SEMAPHORE_WIN32_EXTENSION_NAME;
#else
constexpr VkExternalSemaphoreHandleTypeFlagBits exportHandleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
constexpr const char *exportExtensionName = VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME;
#endif

template <typename Function>
Function loadInstanceFunction(PFN_vkGetInstanceProcAddr getInstanceProcAddr, VkInstance instance, const char *name) {
    return reinterpret_cast<Function>(getInstanceProcAddr(instance, name));
}

template <typename Function>
Function loadDeviceFunction(PFN_vkGetDeviceProcAddr getDeviceProcAddr, VkDevice device, const char *name) {
    return reinterpret_cast<Function>(getDeviceProcAddr(device, name));
}
} // namespace

VulkanTimelineSemaphores::~VulkanTimelineSemaphores() {
    for (const VkSemaphore semaphore : this->semaphores) {
        this->destroySemaphore(this->device, semaphore, nullptr);
    }
    if (this->device != VK_NULL_HANDLE && this->destroyDevice != nullptr) {
        this->destroyDevice(this->device, nullptr);
    }
    if (this->instance != VK_NULL_HANDLE && this->destroyInstance != nullptr) {
        this->destroyInstance(this->instance, nullptr);
    }
#if defined(__linux__)
    if (this->library != nullptr) {
        dlclose(this->library);
    }
#elif defined(_WIN32)
    if (this->library != nullptr) {
        FreeLibrary(static_cast<HMODULE>(this->library));
    }
#endif
}

TestResult VulkanTimelineSemaphores::create(ze_device_handle_t levelZeroDevice, uint32_t semaphoreCount) {
    if (const TestResult result = this->loadLibrary(); result != TestResult::Success) {
        return result;
    }

    const auto createInstance = loadInstanceFunction<PFN_vkCreateInstance>(this->getInstanceProcAddr, VK_NULL_HANDLE, "vkCreateInstance");
    if (createInstance == nullptr) {
        return TestResult::DriverFunctionNotFound;
    }
    VkApplicationInfo applicationInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    applicationInfo.apiVersion = VK_API_VERSION_1_2;
    VkInstanceCreateInfo instanceCreateInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instanceCreateInfo.pApplicationInfo = &applicationInfo;
    if (createInstance(&instanceCreateInfo, nullptr, &this->instance) != VK_SUCCESS) {
        this->instance = VK_NULL_HANDLE;
        return TestResult::DeviceNotCapable;
    }

    this->destroyInstance = loadInstanceFunction<PFN_vkDestroyInstance>(this->getInstanceProcAddr, this->instance, "vkDestroyInstance");
    this->enumeratePhysicalDevices = loadInstanceFunction<PFN_vkEnumeratePhysicalDevices>(this->getInstanceProcAddr, this->instance, "vkEnumeratePhysicalDevices");
    this->getPhysicalDeviceProperties = loadInstanceFunction<PFN_vkGetPhysicalDeviceProperties>(this->getInstanceProcAddr, this->instance, "vkGetPhysicalDeviceProperties");
    this->getPhysicalDeviceProperties2 = loadInstanceFunction<PFN_vkGetPhysicalDeviceProperties2>(this->getInstanceProcAddr, this->instance, "vkGetPhysicalDeviceProperties2");
    this->enumerateDeviceExtensionProperties = loadInstanceFunction<PFN_vkEnumerateDeviceExtensionProperties>(this->getInstanceProcAddr, this->instance, "vkEnumerateDeviceExtensionProperties");
    this->getPhysicalDeviceFeatures2 = loadInstanceFunction<PFN_vkGetPhysicalDeviceFeatures2>(this->getInstanceProcAddr, this->instance, "vkGetPhysicalDeviceFeatures2");
    this->getPhysicalDeviceExternalSemaphoreProperties = loadInstanceFunction<PFN_vkGetPhysicalDeviceExternalSemaphoreProperties>(this->getInstanceProcAddr, this->instance, "vkGetPhysicalDeviceExternalSemaphoreProperties");
    this->createDeviceFunction = loadInstanceFunction<PFN_vkCreateDevice>(this->getInstanceProcAddr, this->instance, "vkCreateDevice");
    this->getDeviceProcAddr = loadInstanceFunction<PFN_vkGetDeviceProcAddr>(this->getInstanceProcAddr, this->instance, "vkGetDeviceProcAddr");
    if (this->destroyInstance == nullptr || this->enumeratePhysicalDevices == nullptr || this->getPhysicalDeviceProperties == nullptr ||
        this->getPhysicalDeviceProperties2 == nullptr || this->enumerateDeviceExtensionProperties == nullptr || this->getPhysicalDeviceFeatures2 == nullptr ||
        this->getPhysicalDeviceExternalSemaphoreProperties == nullptr || this->createDeviceFunction == nullptr || this->getDeviceProcAddr == nullptr) {
        return TestResult::DriverFunctionNotFound;
    }

    if (const TestResult result = this->selectPhysicalDevice(levelZeroDevice); result != TestResult::Success) {
        return result;
    }
    if (const TestResult result = this->createDevice(); result != TestResult::Success) {
        return result;
    }

    VkExportSemaphoreCreateInfo exportCreateInfo{VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO};
    exportCreateInfo.handleTypes = exportHandleType;
    VkSemaphoreTypeCreateInfo typeCreateInfo{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO};
    typeCreateInfo.pNext = &exportCreateInfo;
    typeCreateInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    typeCreateInfo.initialValue = 0u;
    VkSemaphoreCreateInfo semaphoreCreateInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    semaphoreCreateInfo.pNext = &typeCreateInfo;

    this->semaphores.reserve(semaphoreCount);
    for (auto i = 0u; i < semaphoreCount; ++i) {
        VkSemaphore semaphore = VK_NULL_HANDLE;
        if (this->createSemaphore(this->device, &semaphoreCreateInfo, nullptr, &semaphore) != VK_SUCCESS) {
            return TestResult::Error;
        }
        this->semaphores.push_back(semaphore);
    }
    return TestResult::Success;
}

#if defined(_WIN32)
TestResult VulkanTimelineSemaphores::exportWin32Handle(uint32_t semaphoreIndex, void *&handle) {
    VkSemaphoreGetWin32HandleInfoKHR getHandleInfo{VK_STRUCTURE_TYPE_SEMAPHORE_GET_WIN32_HANDLE_INFO_KHR};
    getHandleInfo.semaphore = this->semaphores[semaphoreIndex];
    getHandleInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_WIN32_BIT;
    HANDLE win32Handle = nullptr;
    if (this->getSemaphoreWin32Handle(this->device, &getHandleInfo, &win32Handle) != VK_SUCCESS) {
        return TestResult::Error;
    }
    handle = win32Handle;
    return TestResult::Success;
}
#else
TestResult VulkanTimelineSemaphores::exportFileDescriptor(uint32_t semaphoreIndex, int &fileDescriptor) {
    VkSemaphoreGetFdInfoKHR getFdInfo{VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR};
    getFdInfo.semaphore = this->semaphores[semaphoreIndex];
    getFdInfo.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    if (this->getSemaphoreFd(this->device, &getFdInfo, &fileDescriptor) != VK_SUCCESS) {
        return TestResult::Error;
    }
    return TestResult::Success;
}
#endif

TestResult VulkanTimelineSemaphores::loadLibrary() {
#if defined(__linux__)
    this->library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (this->library == nullptr) {
        return TestResult::DeviceNotCapable;
    }
    this->getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(this->library, "vkGetInstanceProcAddr"));
    if (this->getInstanceProcAddr == nullptr) {
        return TestResult::DriverFunctionNotFound;
    }
    return TestResult::Success;
#elif defined(_WIN32)
    const HMODULE module = LoadLibraryA("vulkan-1.dll");
    if (module == nullptr) {
        return TestResult::DeviceNotCapable;
    }
    this->library = module;
    this->getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(module, "vkGetInstanceProcAddr"));
    if (this->getInstanceProcAddr == nullptr) {
        return TestResult::DriverFunctionNotFound;
    }
    return TestResult::Success;
#else
    return TestResult::ApiNotCapable;
#endif
}

TestResult VulkanTimelineSemaphores::selectPhysicalDevice(ze_device_handle_t levelZeroDevice) {
    uint32_t physicalDeviceCount = 0u;
    if (this->enumeratePhysicalDevices(this->instance, &physicalDeviceCount, nullptr) != VK_SUCCESS) {
        return TestResult::Error;
    }
    std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
    if (this->enumeratePhysicalDevices(this->instance, &physicalDeviceCount, physicalDevices.data()) != VK_SUCCESS) {
        return TestResult::Error;
    }

    for (const VkPhysicalDevice candidate : physicalDevices) {
        if (this->isSameDevice(candidate, levelZeroDevice) && this->isPhysicalDeviceCapable(candidate)) {
            this->physicalDevice = candidate;
            return TestResult::Success;
        }
    }
    return TestResult::DeviceNotCapable;
}

bool VulkanTimelineSemaphores::isSameDevice(VkPhysicalDevice candidate, ze_device_handle_t levelZeroDevice) const {
#if defined(_WIN32)
    ze_device_luid_ext_properties_t levelZeroLuid{ZE_STRUCTURE_TYPE_DEVICE_LUID_EXT_PROPERTIES};
    ze_device_properties_t levelZeroProperties{ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES};
    levelZeroProperties.pNext = &levelZeroLuid;
    if (zeDeviceGetProperties(levelZeroDevice, &levelZeroProperties) != ZE_RESULT_SUCCESS) {
        return false;
    }
    VkPhysicalDeviceIDProperties idProperties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
    VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
    properties.pNext = &idProperties;
    this->getPhysicalDeviceProperties2(candidate, &properties);
    static_assert(sizeof(levelZeroLuid.luid.id) == VK_LUID_SIZE);
    return idProperties.deviceLUIDValid == VK_TRUE && std::memcmp(idProperties.deviceLUID, levelZeroLuid.luid.id, VK_LUID_SIZE) == 0;
#else
    if (!this->hasDeviceExtension(candidate, VK_EXT_PCI_BUS_INFO_EXTENSION_NAME)) {
        return false;
    }
    ze_pci_ext_properties_t levelZeroPci{ZE_STRUCTURE_TYPE_PCI_EXT_PROPERTIES};
    if (zeDevicePciGetPropertiesExt(levelZeroDevice, &levelZeroPci) != ZE_RESULT_SUCCESS) {
        return false;
    }
    VkPhysicalDevicePCIBusInfoPropertiesEXT pciBusInfo{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT};
    VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
    properties.pNext = &pciBusInfo;
    this->getPhysicalDeviceProperties2(candidate, &properties);
    return pciBusInfo.pciDomain == levelZeroPci.address.domain && pciBusInfo.pciBus == levelZeroPci.address.bus &&
           pciBusInfo.pciDevice == levelZeroPci.address.device && pciBusInfo.pciFunction == levelZeroPci.address.function;
#endif
}

bool VulkanTimelineSemaphores::hasDeviceExtension(VkPhysicalDevice candidate, const char *extensionName) const {
    uint32_t extensionCount = 0u;
    if (this->enumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr) != VK_SUCCESS) {
        return false;
    }
    std::vector<VkExtensionProperties> extensions(extensionCount);
    if (this->enumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data()) != VK_SUCCESS) {
        return false;
    }
    for (const VkExtensionProperties &extension : extensions) {
        if (std::strcmp(extension.extensionName, extensionName) == 0) {
            return true;
        }
    }
    return false;
}

bool VulkanTimelineSemaphores::isPhysicalDeviceCapable(VkPhysicalDevice candidate) const {
    VkPhysicalDeviceProperties properties{};
    this->getPhysicalDeviceProperties(candidate, &properties);
    if (properties.apiVersion < VK_API_VERSION_1_2) {
        return false;
    }
    if (!this->hasDeviceExtension(candidate, exportExtensionName)) {
        return false;
    }

    VkPhysicalDeviceVulkan12Features vulkan12Features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    features.pNext = &vulkan12Features;
    this->getPhysicalDeviceFeatures2(candidate, &features);
    if (vulkan12Features.timelineSemaphore != VK_TRUE) {
        return false;
    }

    VkSemaphoreTypeCreateInfo typeCreateInfo{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO};
    typeCreateInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    VkPhysicalDeviceExternalSemaphoreInfo externalSemaphoreInfo{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO};
    externalSemaphoreInfo.pNext = &typeCreateInfo;
    externalSemaphoreInfo.handleType = exportHandleType;
    VkExternalSemaphoreProperties externalSemaphoreProperties{VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES};
    this->getPhysicalDeviceExternalSemaphoreProperties(candidate, &externalSemaphoreInfo, &externalSemaphoreProperties);
    return (externalSemaphoreProperties.externalSemaphoreFeatures & VK_EXTERNAL_SEMAPHORE_FEATURE_EXPORTABLE_BIT) != 0;
}

TestResult VulkanTimelineSemaphores::createDevice() {
    const float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueCreateInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueCreateInfo.queueFamilyIndex = 0u;
    queueCreateInfo.queueCount = 1u;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    VkPhysicalDeviceVulkan12Features vulkan12Features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    vulkan12Features.timelineSemaphore = VK_TRUE;
    const char *const extensionName = exportExtensionName;
    VkDeviceCreateInfo deviceCreateInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceCreateInfo.pNext = &vulkan12Features;
    deviceCreateInfo.queueCreateInfoCount = 1u;
    deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
    deviceCreateInfo.enabledExtensionCount = 1u;
    deviceCreateInfo.ppEnabledExtensionNames = &extensionName;
    if (this->createDeviceFunction(this->physicalDevice, &deviceCreateInfo, nullptr, &this->device) != VK_SUCCESS) {
        this->device = VK_NULL_HANDLE;
        return TestResult::Error;
    }

    this->destroyDevice = loadDeviceFunction<PFN_vkDestroyDevice>(this->getDeviceProcAddr, this->device, "vkDestroyDevice");
    this->createSemaphore = loadDeviceFunction<PFN_vkCreateSemaphore>(this->getDeviceProcAddr, this->device, "vkCreateSemaphore");
    this->destroySemaphore = loadDeviceFunction<PFN_vkDestroySemaphore>(this->getDeviceProcAddr, this->device, "vkDestroySemaphore");
#if defined(_WIN32)
    this->getSemaphoreWin32Handle = loadDeviceFunction<PFN_vkGetSemaphoreWin32HandleKHR>(this->getDeviceProcAddr, this->device, "vkGetSemaphoreWin32HandleKHR");
    const bool hasExportFunction = this->getSemaphoreWin32Handle != nullptr;
#else
    this->getSemaphoreFd = loadDeviceFunction<PFN_vkGetSemaphoreFdKHR>(this->getDeviceProcAddr, this->device, "vkGetSemaphoreFdKHR");
    const bool hasExportFunction = this->getSemaphoreFd != nullptr;
#endif
    if (this->destroyDevice == nullptr || this->createSemaphore == nullptr || this->destroySemaphore == nullptr || !hasExportFunction) {
        return TestResult::DriverFunctionNotFound;
    }
    return TestResult::Success;
}
