#
# Copyright (C) 2022-2026 Intel Corporation
#
# SPDX-License-Identifier: MIT
#

add_benchmark(api_overhead_benchmark ocl l0 sycl syclpreview ur ol vk all)
if(BUILD_L0)
    foreach(TARGET_NAME api_overhead_benchmark_l0 api_overhead_benchmark)
        if(TARGET ${TARGET_NAME})
            target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/third_party/vulkan-sdk/include)
            target_link_libraries(${TARGET_NAME} PRIVATE ${CMAKE_DL_LIBS})
        endif()
    endforeach()
endif()
add_subdirectories()
