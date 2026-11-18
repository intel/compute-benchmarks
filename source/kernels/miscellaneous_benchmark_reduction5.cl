/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

__kernel void reduction(__global uint2 *results) {
    uint2 values = results[get_global_id(0)];
    uint value = values.x + values.y;
    local uint localSums[512u];
    localSums[get_local_id(0)] = value;
    barrier(CLK_LOCAL_MEM_FENCE);
    int local_id = get_local_id(0);

    for (int size = get_local_size(0)/2; size>1; size >>= 1)
    {
        if (local_id < size)
            value = localSums[local_id*2] + localSums[local_id*2+1];

        // All threads must reach barrier
        barrier(CLK_LOCAL_MEM_FENCE);

        if (local_id < size)
            localSums[local_id] = value;

        // All threads must reach barrier
        barrier(CLK_LOCAL_MEM_FENCE);
    }

    if(get_local_id(0)==0){
        atomic_add(&(((global uint*)results)[get_global_size(0)*2]), localSums[0] + localSums[1]);
    }
}
