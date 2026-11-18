/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/argument/bitmap_argument.h"
#include "framework/argument/enum/copy_direction_argument.h"
#include "framework/argument/enum/engine_argument.h"
#include "framework/argument/enum/host_placement_argument.h"
#include "framework/test_case/test_case.h"
#include "framework/utility/common_help_message.h"

#include "definitions/peer_copy_arguments.h"

#include <limits>

inline constexpr size_t maxHostCopyDeviceCount = 16;
inline constexpr size_t hostCopyKernelElementSize = 16;
inline constexpr size_t competingCopySizeFactor = 2;
inline constexpr uint32_t maxCompetingCopyRepeats = 64;

using HostCopyDevicesArgument = BitmaskArgument<maxHostCopyDeviceCount, false>;

struct UsmHostCopyAllDevicesArguments : TestCaseArgumentContainer {
    HostCopyDevicesArgument devices;
    NonNegativeIntegerArgument measuredDevice;
    ByteSizeArgument size;
    CopyDirectionArgument measuredDirection;
    BooleanArgument bidirectional;
    EngineArgument h2dEngine;
    EngineArgument d2hEngine;
    BooleanArgument useKernel;
    HostPlacementArgument hostPlacement;
    BooleanArgument useEvents;

    UsmHostCopyAllDevicesArguments()
        : devices(*this, "devices", "A bit mask of the root devices that copy at the same time, the rightmost bit is root device 0"),
          measuredDevice(*this, "measuredDevice", "Root device whose copy is measured, it has to be selected in devices"),
          size(*this, "size", "Size of the measured copy. Every other copy is twice as large and is repeated back to back, twice as many times whenever it ends before the measured copy, up to 64 times"),
          measuredDirection(*this, "measuredDirection", "Direction of the copies of every device, the measured copy included"),
          bidirectional(*this, "bidirectional", "Every device also copies in the other direction, on the engine of that direction, which has to differ from the engine of the measured direction"),
          h2dEngine(*this, "h2dEngine", "Engine used for the host to device copies"),
          d2hEngine(*this, "d2hEngine", "Engine used for the device to host copies"),
          useKernel(*this, "useKernel", "The copies in the measured direction are done by a copy kernel instead of a memory copy command. The copies in the other direction stay memory copy commands"),
          hostPlacement(*this, "hostPlacement", "PerDeviceContext creates one context per device, so the host buffers of each device come from the NUMA node of that device. SharedContext creates one context for all devices, so every host buffer comes from one node: the node of the device closest to the node of the test thread when its CPUs or memory policy name one node (for example with --numaNode=auto), else the node of the first device of the context. SharedContext is not run with --numaNode set to a node index, as the driver maps host memory placed on a node for the first device of its context only"),
          useEvents(*this, "useEvents", CommonHelpMessage::useEvents()) {}

    Engine getMeasuredEngine() const {
        return measuredDirection == CopyDirection::HostToDevice ? static_cast<Engine>(h2dEngine) : static_cast<Engine>(d2hEngine);
    }

    bool validateArgumentsExtra() const override {
        const HostCopyDevicesArgument::Bitset selectedDevices = devices;
        if (measuredDevice >= maxHostCopyDeviceCount || !selectedDevices.test(measuredDevice)) {
            return false;
        }
        if (bidirectional && static_cast<Engine>(h2dEngine) == static_cast<Engine>(d2hEngine)) {
            return false;
        }
        if (useKernel) {
            return PeerCopyArguments::isComputeEngine(getMeasuredEngine()) && size % hostCopyKernelElementSize == 0 &&
                   competingCopySizeFactor * (size / hostCopyKernelElementSize) <= std::numeric_limits<uint32_t>::max() / 2;
        }
        return true;
    }
};

struct UsmHostCopyAllDevices : TestCase<UsmHostCopyAllDevicesArguments> {
    using TestCase<UsmHostCopyAllDevicesArguments>::TestCase;

    std::string getTestCaseName() const override {
        return "UsmHostCopyAllDevices";
    }

    std::string getHelp() const override {
        return "measures the bandwidth of a copy between unified host and device memory on one root device while every "
               "other selected root device copies in the same direction. Optionally every device also copies in the "
               "other direction. Every copy other than the measured one is twice the measured size and runs on an in-order "
               "command list. When one of them ends before the measured copy, the iteration is repeated without a result "
               "and that copy is repeated back to back twice as many times, so all devices share the host link and host memory for the whole measured copy. All copies are released by "
               "host-signalled events, the copies of the measured device last, on immediate command lists. Reports the measured copy and 'Total', the bytes of "
               "all copies of all devices divided by the time until the last copy completes, which is always measured "
               "with the CPU timer. --numaNode=auto runs the test on the CPUs of the NUMA node of the measured device. "
               "--numaNode with a node index runs it on that node and takes every host buffer from that node.";
    }
};
