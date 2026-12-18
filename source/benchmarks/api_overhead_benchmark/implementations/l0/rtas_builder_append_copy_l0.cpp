/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/l0/levelzero.h"
#include "framework/test_case/register_test_case.h"
#include "framework/utility/timer.h"

#include "definitions/rtas_builder_append_copy.h"

#include <array>
#include <vector>

using namespace L0;

static TestResult run(const RTASBuilderAppendCopyArguments &arguments, Statistics &statistics) {
    const MeasurementFields typeSelector(MeasurementUnit::Microseconds, MeasurementType::Cpu);

    if (isNoopRun()) {
        statistics.pushUnitAndType(typeSelector.getUnit(), typeSelector.getType());
        return TestResult::Nooped;
    }

    QueueProperties queueProperties = QueueProperties::create().setForceBlitter(arguments.forceBlitter).allowCreationFail();
    LevelZero levelzero(queueProperties);
    if (levelzero.commandQueue == nullptr || !levelzero.isExtensionSupported(ZE_RTAS_EXT_NAME)) {
        return TestResult::DeviceNotCapable;
    }
    Timer timer;

    ze_rtas_device_ext_properties_t rtasDeviceProperties{ZE_STRUCTURE_TYPE_RTAS_DEVICE_EXT_PROPERTIES};
    ze_device_properties_t deviceProperties{ZE_STRUCTURE_TYPE_DEVICE_PROPERTIES};
    deviceProperties.pNext = &rtasDeviceProperties;
    ASSERT_ZE_RESULT_SUCCESS(zeDeviceGetProperties(levelzero.device, &deviceProperties));
    if (rtasDeviceProperties.rtasFormat == ZE_RTAS_FORMAT_EXT_INVALID) {
        return TestResult::DeviceNotCapable;
    }

    const ze_rtas_builder_ext_desc_t builderDesc{ZE_STRUCTURE_TYPE_RTAS_BUILDER_EXT_DESC, nullptr, ZE_RTAS_BUILDER_EXT_VERSION_CURRENT};
    ze_rtas_builder_ext_handle_t builder{};
    const ze_result_t builderResult = zeRTASBuilderCreateExt(levelzero.driver, &builderDesc, &builder);
    if (builderResult == ZE_RESULT_ERROR_DEPENDENCY_UNAVAILABLE) {
        return TestResult::DeviceNotCapable;
    }
    ASSERT_ZE_RESULT_SUCCESS(builderResult);

    std::array<ze_rtas_float3_ext_t, 3> vertices{{{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}}};
    ze_rtas_triangle_indices_uint32_ext_t triangle{0, 1, 2};
    ze_rtas_builder_triangles_geometry_info_ext_t geometry{};
    geometry.geometryType = ZE_RTAS_BUILDER_GEOMETRY_TYPE_EXT_TRIANGLES;
    geometry.geometryMask = 0xFF;
    geometry.triangleFormat = ZE_RTAS_BUILDER_INPUT_DATA_FORMAT_EXT_TRIANGLE_INDICES_UINT32;
    geometry.vertexFormat = ZE_RTAS_BUILDER_INPUT_DATA_FORMAT_EXT_FLOAT3;
    geometry.triangleCount = 1;
    geometry.vertexCount = static_cast<uint32_t>(vertices.size());
    geometry.triangleStride = sizeof(ze_rtas_triangle_indices_uint32_ext_t);
    geometry.vertexStride = sizeof(ze_rtas_float3_ext_t);
    geometry.pTriangleBuffer = &triangle;
    geometry.pVertexBuffer = vertices.data();
    const ze_rtas_builder_geometry_info_ext_t *geometries[] = {reinterpret_cast<const ze_rtas_builder_geometry_info_ext_t *>(&geometry)};

    ze_rtas_builder_build_op_ext_desc_t buildOpDesc{ZE_STRUCTURE_TYPE_RTAS_BUILDER_BUILD_OP_EXT_DESC};
    buildOpDesc.rtasFormat = rtasDeviceProperties.rtasFormat;
    buildOpDesc.buildQuality = ZE_RTAS_BUILDER_BUILD_QUALITY_HINT_EXT_LOW;
    buildOpDesc.ppGeometries = geometries;
    buildOpDesc.numGeometries = 1;
    ze_rtas_builder_ext_properties_t builderProperties{ZE_STRUCTURE_TYPE_RTAS_BUILDER_EXT_PROPERTIES};
    ASSERT_ZE_RESULT_SUCCESS(zeRTASBuilderGetBuildPropertiesExt(builder, &buildOpDesc, &builderProperties));

    const size_t rtasSize = builderProperties.rtasBufferSizeBytesMaxRequired;
    std::vector<uint8_t> scratchBuffer(builderProperties.scratchBufferSizeBytes);
    const ze_host_mem_alloc_desc_t hostAllocDesc{ZE_STRUCTURE_TYPE_HOST_MEM_ALLOC_DESC};
    void *src{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocHost(levelzero.context, &hostAllocDesc, rtasSize, rtasDeviceProperties.rtasBufferAlignment, &src));
    // hParallelOperation is optional in the spec, but the driver dereferences a null handle.
    ze_rtas_parallel_operation_ext_handle_t parallelOperation{};
    ASSERT_ZE_RESULT_SUCCESS(zeRTASParallelOperationCreateExt(levelzero.driver, &parallelOperation));
    const ze_result_t buildResult = zeRTASBuilderBuildExt(builder, &buildOpDesc, scratchBuffer.data(), scratchBuffer.size(), src, rtasSize, parallelOperation, nullptr, nullptr, nullptr);
    if (buildResult != ZE_RESULT_EXT_RTAS_BUILD_DEFERRED) {
        ASSERT_ZE_RESULT_SUCCESS(buildResult);
    }
    ASSERT_ZE_RESULT_SUCCESS(zeRTASParallelOperationJoinExt(parallelOperation));
    ASSERT_ZE_RESULT_SUCCESS(zeRTASParallelOperationDestroyExt(parallelOperation));
    ASSERT_ZE_RESULT_SUCCESS(zeRTASBuilderDestroyExt(builder));

    const ze_device_mem_alloc_desc_t deviceAllocDesc{ZE_STRUCTURE_TYPE_DEVICE_MEM_ALLOC_DESC};
    void *dst{};
    ASSERT_ZE_RESULT_SUCCESS(zeMemAllocDevice(levelzero.context, &deviceAllocDesc, rtasSize, rtasDeviceProperties.rtasBufferAlignment, levelzero.device, &dst));

    const uint32_t appendCount = static_cast<uint32_t>(arguments.appendCount);
    const ze_event_pool_desc_t eventPoolDesc = {ZE_STRUCTURE_TYPE_EVENT_POOL_DESC, nullptr, 0, appendCount};
    ze_event_desc_t eventDesc = {ZE_STRUCTURE_TYPE_EVENT_DESC, nullptr, 0, ZE_EVENT_SCOPE_FLAG_DEVICE, ZE_EVENT_SCOPE_FLAG_DEVICE};
    ze_event_pool_handle_t eventPool{};
    std::vector<ze_event_handle_t> events(appendCount);
    if (arguments.useEvent) {
        ASSERT_ZE_RESULT_SUCCESS(zeEventPoolCreate(levelzero.context, &eventPoolDesc, 0, nullptr, &eventPool));
        for (auto j = 0u; j < appendCount; ++j) {
            eventDesc.index = j;
            ASSERT_ZE_RESULT_SUCCESS(zeEventCreate(eventPool, &eventDesc, &events[j]));
        }
    }

    ze_command_list_desc_t cmdListDesc{ZE_STRUCTURE_TYPE_COMMAND_LIST_DESC};
    cmdListDesc.commandQueueGroupOrdinal = levelzero.commandQueueDesc.ordinal;
    ze_command_list_handle_t cmdList{};
    ASSERT_ZE_RESULT_SUCCESS(zeCommandListCreate(levelzero.context, levelzero.device, &cmdListDesc, &cmdList));

    for (auto i = 0u; i < arguments.iterations; ++i) {
        timer.measureStart();
        for (auto j = 0u; j < appendCount; ++j) {
            ASSERT_ZE_RESULT_SUCCESS(zeRTASBuilderCommandListAppendCopyExt(cmdList, dst, src, rtasSize, events[j], 0, nullptr));
        }
        timer.measureEnd();
        ASSERT_ZE_RESULT_SUCCESS(zeCommandListReset(cmdList));
        statistics.pushFractionalValue(Statistics::FractionalDuration(timer.get()) / appendCount, typeSelector.getUnit(), typeSelector.getType());
    }

    ASSERT_ZE_RESULT_SUCCESS(zeCommandListDestroy(cmdList));
    if (arguments.useEvent) {
        for (auto j = 0u; j < appendCount; ++j) {
            ASSERT_ZE_RESULT_SUCCESS(zeEventDestroy(events[j]));
        }
        ASSERT_ZE_RESULT_SUCCESS(zeEventPoolDestroy(eventPool));
    }
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, dst));
    ASSERT_ZE_RESULT_SUCCESS(zeMemFree(levelzero.context, src));

    return TestResult::Success;
}

static RegisterTestCaseImplementation<RTASBuilderAppendCopy> registerTestCase(run, Api::L0);
