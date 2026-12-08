/*
 * Copyright (C) 2023-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/sycl/sycl.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/combo_profiler.h"
#include "framework/utility/eat_time_constants.h"

#include "definitions/execute_command_list_immediate.h"

#include <gtest/gtest.h>

using namespace SYCL;

static TestResult run(const ExecuteCommandListImmediateArguments &arguments, Statistics &statistics) {
    ComboProfilerWithStats prof(Configuration::get().profilerType);

    if (isNoopRun()) {
        prof.pushNoop(statistics);
        return TestResult::Nooped;
    }

    Sycl sycl{sycl::device{sycl::gpu_selector_v}};
    const size_t gws = 1u;
    const size_t lws = 1u;
    sycl::nd_range<1> range(gws, lws);

    int kernelOperationsCount = static_cast<int>(arguments.kernelExecutionTime * KernelArgConstants::eatTimeCount);
    const auto eat_time = [=]([[maybe_unused]] auto i) {
        if (kernelOperationsCount > 4) {
            volatile int value = kernelOperationsCount;
            while (value > 1) {
                value -= 1;
            }
        }
    };

    for (auto i = 0u; i < arguments.iterations; i++) {
        prof.measureStart();
        sycl::event event{};
        for (auto iteration = 0u; iteration < arguments.amountOfCalls; iteration++) {
            if (arguments.useEventForHostSync) {
                event = sycl.queue.parallel_for(range, event, eat_time);
            } else {
                sycl.queue.parallel_for(range, eat_time);
            }
        }

        if (arguments.measureCompletionTime) {
            if (arguments.useEventForHostSync) {
                event.wait();
            } else {
                sycl.queue.wait();
            }
        }
        prof.measureEnd();
        prof.pushStats(statistics);
    }
    sycl.queue.wait();

    return TestResult::Success;
}

[[maybe_unused]] static RegisterTestCaseImplementation<ExecuteCommandListImmediate> registerTestCase(run, Api::SYCL);
