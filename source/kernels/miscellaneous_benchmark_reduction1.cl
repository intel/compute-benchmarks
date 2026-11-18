/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

__kernel void reduction(__global uint *results) {
    if(get_global_id(0) != 0 )
    atomic_add(&results[0], results[get_global_id(0)]);
}
