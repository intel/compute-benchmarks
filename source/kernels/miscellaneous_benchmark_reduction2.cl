/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

__kernel void reduction(__global uint4 *results) {
    uint4 values = results[get_global_id(0)];
    uint value = values.x + values.y + values.z + values.w;
    local uint localSums[256u];
    localSums[get_local_id(0)] = value;
    barrier(CLK_LOCAL_MEM_FENCE);
    if(get_local_id(0)==0){
        uint sum = 0u;
        for(int i = 0 ; i < 256u ; i++ ){
            sum += localSums[i];
        }
        atomic_add(&(((global uint*)results)[get_global_size(0)*4]), sum);
    }
}
