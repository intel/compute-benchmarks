/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/ocl/opencl.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/memory_constants.h"
#include "framework/utility/timer.h"

#include "definitions/event_query_profiling_data.h"

#include <algorithm>
#include <gtest/gtest.h>
#include <vector>

using namespace OCL;

static TestResult run(const EventQueryProfilingDataArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    QueueProperties queueProperties = QueueProperties::create().setProfiling(true);
    Opencl opencl(queueProperties);
    cl_int retVal{};
    Timer timer;

    constexpr size_t bufferSize = 128u * MemoryConstants::kiloByte;
    size_t totalSize{};
    size_t offset = 0u;

    switch (arguments.splitCount) {
    case 1u:
        totalSize = bufferSize;
        break;
    case 2u:
        totalSize = bufferSize + 4u;
        break;
    case 3u:
        totalSize = bufferSize + 68u;
        offset = 4u;
        break;
    default:
        return TestResult::InvalidArgs;
    }

    const size_t fillSize = totalSize - offset;

    std::vector<uint8_t> initialData(totalSize, 0u);
    cl_mem buffer = clCreateBuffer(opencl.context, CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR, totalSize, initialData.data(), &retVal);
    ASSERT_CL_SUCCESS(retVal);

    const cl_uchar pattern = 0xAB;

    for (auto i = 0u; i < arguments.iterations; ++i) {
        std::vector<cl_event> events(arguments.eventCount);
        for (auto j = 0u; j < arguments.eventCount; ++j) {
            ASSERT_CL_SUCCESS(clEnqueueFillBuffer(opencl.commandQueue, buffer, &pattern, sizeof(pattern), offset, fillSize, 0, nullptr, &events[j]));
        }

        ASSERT_CL_SUCCESS(clFinish(opencl.commandQueue));

        timer.measureStart();
        for (auto j = 0u; j < arguments.eventCount; ++j) {
            cl_ulong value{};
            ASSERT_CL_SUCCESS(clGetEventProfilingInfo(events[j], CL_PROFILING_COMMAND_START, sizeof(cl_ulong), &value, nullptr));
        }
        timer.measureEnd();
        const auto startTime = timer.get();
        statistics.pushFractionalValue(Statistics::FractionalDuration(startTime) / arguments.eventCount, typeSelector.getUnit(), typeSelector.getType(), "Initial");

        timer.measureStart();
        for (auto j = 0u; j < arguments.eventCount; ++j) {
            cl_ulong value{};
            ASSERT_CL_SUCCESS(clGetEventProfilingInfo(events[j], CL_PROFILING_COMMAND_END, sizeof(cl_ulong), &value, nullptr));
        }
        timer.measureEnd();
        const auto endTime = timer.get();
        statistics.pushFractionalValue(Statistics::FractionalDuration(endTime) / arguments.eventCount, typeSelector.getUnit(), typeSelector.getType(), "Cached");

        statistics.pushFractionalValue(Statistics::FractionalDuration(startTime + endTime) / (2u * arguments.eventCount), typeSelector.getUnit(), typeSelector.getType(), "Average");

        for (auto j = 0u; j < arguments.eventCount; ++j) {
            ASSERT_CL_SUCCESS(clReleaseEvent(events[j]));
        }
    }

    std::vector<uint8_t> hostBuffer(totalSize);
    ASSERT_CL_SUCCESS(clEnqueueReadBuffer(opencl.commandQueue, buffer, CL_BLOCKING, 0, totalSize, hostBuffer.data(), 0, nullptr, nullptr));

    std::vector<uint8_t> expected = std::move(initialData);
    std::fill(expected.begin() + offset, expected.end(), pattern);
    if (memcmp(hostBuffer.data(), expected.data(), totalSize) != 0) {
        return TestResult::VerificationFail;
    }

    ASSERT_CL_SUCCESS(clReleaseMemObject(buffer));

    return TestResult::Success;
}

[[maybe_unused]] static RegisterTestCaseImplementation<EventQueryProfilingData> registerTestCase(run, Api::OpenCL);
