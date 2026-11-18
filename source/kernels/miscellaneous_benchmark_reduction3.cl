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
    if(get_local_id(0)==0){
        uint sum = 0u;
        for(int i = 0 ; i < 512u ; i++ ){
            sum += localSums[i];
        }
        atomic_add(&(((global uint*)results)[get_global_size(0)*2]), sum);
    }
}
