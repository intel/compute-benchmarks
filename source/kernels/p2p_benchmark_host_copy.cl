/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

kernel void host_copy(global const uint4 *src, global uint4 *dst, uint elementCount) {
    const uint stride = (uint)get_global_size(0);
    uint index = (uint)get_global_id(0);

    for (; index + (PIPE_DEPTH - 1) * stride < elementCount; index += PIPE_DEPTH * stride) {
        uint4 pipe[PIPE_DEPTH];
#pragma unroll
        for (uint load = 0; load < PIPE_DEPTH; load++) {
            pipe[load] = src[index + load * stride];
        }
#pragma unroll
        for (uint store = 0; store < PIPE_DEPTH; store++) {
            dst[index + store * stride] = pipe[store];
        }
    }

    for (; index < elementCount; index += stride) {
        dst[index] = src[index];
    }
}
