/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/abstract/enum_argument.h"
#include "framework/enum/host_placement.h"

struct HostPlacementArgument : EnumArgument<HostPlacementArgument, HostPlacement> {
    using EnumArgument::EnumArgument;
    ThisType &operator=(EnumType newValue) {
        this->value = newValue;
        markAsParsed();
        return *this;
    }

    static constexpr const char *enumName = "host placement";
    const static inline EnumType invalidEnumValue = EnumType::Unknown;
    const static inline EnumType enumValues[2] = {EnumType::PerDeviceContext, EnumType::SharedContext};
    static constexpr const char *enumValuesNames[2] = {"PerDeviceContext", "SharedContext"};
};
