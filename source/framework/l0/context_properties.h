/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/configuration.h"
#include "framework/enum/device_selection.h"

#include <cstddef>
#include <optional>

namespace L0 {
struct ContextProperties {
    DeviceSelection deviceSelection = DeviceSelection::Unknown;
    bool requireCreationSuccess = true;
    bool createContext = true;
    bool fakeSubDeviceAllowed = false;
    std::optional<size_t> rootDeviceIndex{};

    static ContextProperties create() {
        return ContextProperties()
            .setDeviceSelection(Configuration::get().subDeviceSelection);
    }

    ContextProperties &setDeviceSelection(DeviceSelection newValue) {
        this->deviceSelection = newValue;
        return *this;
    }

    // Context over this root device only, so its host allocations take their pages from the NUMA node of this device.
    // In a context of several devices they come from the device closest to the node of the calling thread, or from
    // the first device of the context when the thread is not on one node.
    ContextProperties &setRootDeviceOnly(size_t newRootDeviceIndex) {
        this->rootDeviceIndex = newRootDeviceIndex;
        return *this;
    }

    ContextProperties &disable() {
        createContext = false;
        return *this;
    }

    ContextProperties &createSingleFakeSubDeviceIfNeeded() {
        this->fakeSubDeviceAllowed = true;
        return *this;
    }

    ContextProperties &allowCreationFail() {
        requireCreationSuccess = false;
        return *this;
    }
};
} // namespace L0
