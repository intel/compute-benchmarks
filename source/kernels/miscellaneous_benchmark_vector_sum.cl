/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

__kernel void sum(__global uint *results , __global uint * vectorA , __global uint* vectorB) {
    const int index = get_global_id(2) * get_global_size(0)  * get_global_size(1) + get_global_id(1) * get_global_size(0) + get_global_id(0);
    results[index] = vectorA[index] + vectorB[index];
}
