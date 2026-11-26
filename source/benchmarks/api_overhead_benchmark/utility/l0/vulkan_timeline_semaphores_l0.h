/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include <cstdint>
#include <level_zero/ze_api.h>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

enum class TestResult;

class VulkanTimelineSemaphores {
  public:
    VulkanTimelineSemaphores() = default;
    VulkanTimelineSemaphores(const VulkanTimelineSemaphores &) = delete;
    VulkanTimelineSemaphores &operator=(const VulkanTimelineSemaphores &) = delete;
    ~VulkanTimelineSemaphores();

    TestResult create(ze_device_handle_t levelZeroDevice, uint32_t semaphoreCount);
#if defined(_WIN32)
    TestResult exportWin32Handle(uint32_t semaphoreIndex, void *&handle);
#else
    TestResult exportFileDescriptor(uint32_t semaphoreIndex, int &fileDescriptor);
#endif

  private:
    TestResult loadLibrary();
    TestResult selectPhysicalDevice(ze_device_handle_t levelZeroDevice);
    bool isSameDevice(VkPhysicalDevice candidate, ze_device_handle_t levelZeroDevice) const;
    bool hasDeviceExtension(VkPhysicalDevice candidate, const char *extensionName) const;
    bool isPhysicalDeviceCapable(VkPhysicalDevice candidate) const;
    TestResult createDevice();

    void *library = nullptr;
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    PFN_vkDestroyInstance destroyInstance = nullptr;
    PFN_vkEnumeratePhysicalDevices enumeratePhysicalDevices = nullptr;
    PFN_vkGetPhysicalDeviceProperties getPhysicalDeviceProperties = nullptr;
    PFN_vkGetPhysicalDeviceProperties2 getPhysicalDeviceProperties2 = nullptr;
    PFN_vkEnumerateDeviceExtensionProperties enumerateDeviceExtensionProperties = nullptr;
    PFN_vkGetPhysicalDeviceFeatures2 getPhysicalDeviceFeatures2 = nullptr;
    PFN_vkGetPhysicalDeviceExternalSemaphoreProperties getPhysicalDeviceExternalSemaphoreProperties = nullptr;
    PFN_vkCreateDevice createDeviceFunction = nullptr;
    PFN_vkGetDeviceProcAddr getDeviceProcAddr = nullptr;
    PFN_vkDestroyDevice destroyDevice = nullptr;
    PFN_vkCreateSemaphore createSemaphore = nullptr;
    PFN_vkDestroySemaphore destroySemaphore = nullptr;
#if defined(_WIN32)
    PFN_vkGetSemaphoreWin32HandleKHR getSemaphoreWin32Handle = nullptr;
#else
    PFN_vkGetSemaphoreFdKHR getSemaphoreFd = nullptr;
#endif

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    std::vector<VkSemaphore> semaphores;
};
