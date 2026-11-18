/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

__kernel void reduction(__global uint4 *results, __global uint* partialSums) {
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
        partialSums[get_group_id(0)] = sum;
    }
}

__kernel void reduction2(__global uint4 *results, __global uint* partialSums, uint count) {
    uint finalSum = 0;
    for(int i=0 ; i< count ; i++){
        finalSum += partialSums[i];
    }
    partialSums[0] = finalSum;
}
