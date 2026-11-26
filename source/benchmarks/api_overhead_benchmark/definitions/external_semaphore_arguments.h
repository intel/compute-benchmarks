/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/basic_argument.h"
#include "framework/test_case/test_case_argument_container.h"

struct ExternalSemaphoreArguments : TestCaseArgumentContainer {
    PositiveIntegerArgument semaphoreCount;

    ExternalSemaphoreArguments()
        : semaphoreCount(*this, "semaphoreCount", "Number of external semaphores passed to one append") {}
};
