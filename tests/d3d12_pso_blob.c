/*
 * Copyright 2016-2017 Józef Kucia for CodeWeavers
 * Copyright 2020-2021 Philip Rebohle for Valve Corporation
 * Copyright 2020-2021 Joshua Ashton for Valve Corporation
 * Copyright 2020-2021 Hans-Kristian Arntzen for Valve Corporation
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#define VKD3D_DBG_CHANNEL VKD3D_DBG_CHANNEL_API
#include "d3d12_crosstest.h"

void test_get_cached_blob(void)
{
    D3D12_COMPUTE_PIPELINE_STATE_DESC compute_desc;
    D3D12_ROOT_SIGNATURE_DESC root_signature_desc;
    ID3D12RootSignature *root_signature_alt;
    ID3D12RootSignature *root_signature;
    struct test_context context;
    ID3D12PipelineState *state;
    ID3D12Device *device;
    ID3DBlob *blob;
    HRESULT hr;

#if 0
    [numthreads(1,1,1)]
    void main() { }
#endif
    static const DWORD cs_dxbc[] =
    {
        0x43425844, 0x1acc3ad0, 0x71c7b057, 0xc72c4306, 0xf432cb57, 0x00000001, 0x00000074, 0x00000003, 
        0x0000002c, 0x0000003c, 0x0000004c, 0x4e475349, 0x00000008, 0x00000000, 0x00000008, 0x4e47534f, 
        0x00000008, 0x00000000, 0x00000008, 0x58454853, 0x00000020, 0x00050050, 0x00000008, 0x0100086a, 
        0x0400009b, 0x00000001, 0x00000001, 0x00000001, 0x0100003e,
    };

#if 0
    [numthreads(2,1,1)]
    void main() { }
#endif
    static const DWORD cs_dxbc_2[] =
    {
        0x43425844, 0xcdd3f1fb, 0x7e892d91, 0xe5a2ea15, 0xab4fc56d, 0x00000001, 0x00000074, 0x00000003,
        0x0000002c, 0x0000003c, 0x0000004c, 0x4e475349, 0x00000008, 0x00000000, 0x00000008, 0x4e47534f,
        0x00000008, 0x00000000, 0x00000008, 0x58454853, 0x00000020, 0x00050050, 0x00000008, 0x0100086a,
        0x0400009b, 0x00000002, 0x00000001, 0x00000001, 0x0100003e,
    };

    if (!init_test_context(&context, NULL))
        return;

    device = context.device;

    memset(&root_signature_desc, 0, sizeof(root_signature_desc));
    hr = create_root_signature(device, &root_signature_desc, &root_signature);
    ok(hr == S_OK, "Failed to create root signature, hr %#x.\n", (int)hr);

    root_signature_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    hr = create_root_signature(device, &root_signature_desc, &root_signature_alt);
    ok(hr == S_OK, "Failed to create root signature, hr %#x.\n", (int)hr);

    memset(&compute_desc, 0, sizeof(compute_desc));
    compute_desc.pRootSignature = root_signature;
    compute_desc.CS.pShaderBytecode = cs_dxbc;
    compute_desc.CS.BytecodeLength = sizeof(cs_dxbc);

    hr = ID3D12Device_CreateComputePipelineState(device,
            &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to create compute pipeline, hr %#x.\n", (int)hr);

    hr = ID3D12PipelineState_GetCachedBlob(state, &blob);
    ok(hr == S_OK, "Failed to get cached blob, hr %#x.\n", (int)hr);
    ok(ID3D10Blob_GetBufferSize(blob) > 0, "Cached blob is empty.\n");

    ID3D12PipelineState_Release(state);

    compute_desc.CachedPSO.pCachedBlob = ID3D10Blob_GetBufferPointer(blob);
    compute_desc.CachedPSO.CachedBlobSizeInBytes = ID3D10Blob_GetBufferSize(blob);

    hr = ID3D12Device_CreateComputePipelineState(device,
            &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to create compute pipeline, hr %#x.\n", (int)hr);

    ID3D12PipelineState_Release(state);

    /* Using mismatched shader code must fail. */
    compute_desc.CS.pShaderBytecode = cs_dxbc_2;
    compute_desc.CS.BytecodeLength = sizeof(cs_dxbc_2);
    hr = ID3D12Device_CreateComputePipelineState(device,
            &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    /* Using mismatched root signature must fail. */
    compute_desc.CS.pShaderBytecode = cs_dxbc;
    compute_desc.CS.BytecodeLength = sizeof(cs_dxbc);
    compute_desc.pRootSignature = root_signature_alt;
    hr = ID3D12Device_CreateComputePipelineState(device,
            &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    ID3D12RootSignature_Release(root_signature);
    ID3D12RootSignature_Release(root_signature_alt);

    ID3D10Blob_Release(blob);
    destroy_test_context(&context);
}

static ID3D12RootSignature *create_static_sampler_cs_root_signature(ID3D12Device *device,
        const D3D12_STATIC_SAMPLER_DESC *sampler_desc)
{
    D3D12_ROOT_SIGNATURE_DESC rs_desc;
    D3D12_DESCRIPTOR_RANGE srv_range;
    D3D12_ROOT_PARAMETER rs_params[3];
    ID3D12RootSignature *rs = NULL;
    HRESULT hr;

    memset(&rs_desc, 0, sizeof(rs_desc));
    memset(rs_params, 0, sizeof(rs_params));
    memset(&srv_range, 0, sizeof(srv_range));

    rs_params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    rs_params[0].Constants.ShaderRegister = 0;
    rs_params[0].Constants.Num32BitValues = 3;
    rs_params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    rs_params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    rs_params[1].Descriptor.ShaderRegister = 0;
    rs_params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srv_range.NumDescriptors = 1;
    srv_range.BaseShaderRegister = 0;
    rs_params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rs_params[2].DescriptorTable.NumDescriptorRanges = 1;
    rs_params[2].DescriptorTable.pDescriptorRanges = &srv_range;
    rs_params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    rs_desc.NumParameters = ARRAY_SIZE(rs_params);
    rs_desc.pParameters = rs_params;
    rs_desc.NumStaticSamplers = 1;
    rs_desc.pStaticSamplers = sampler_desc;

    hr = create_root_signature(device, &rs_desc, &rs);
    ok(hr == S_OK, "Failed to create root signature, hr %#x.\n", (int)hr);
    return rs;
}

static ID3D12RootSignature *create_static_sampler_ps_root_signature(ID3D12Device *device,
        const D3D12_STATIC_SAMPLER_DESC *sampler_desc)
{
    D3D12_ROOT_SIGNATURE_DESC rs_desc;
    D3D12_DESCRIPTOR_RANGE srv_range;
    D3D12_ROOT_PARAMETER rs_param;
    ID3D12RootSignature *rs = NULL;
    HRESULT hr;

    memset(&rs_desc, 0, sizeof(rs_desc));
    memset(&rs_param, 0, sizeof(rs_param));
    memset(&srv_range, 0, sizeof(srv_range));

    srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srv_range.NumDescriptors = 2;
    srv_range.BaseShaderRegister = 0;
    rs_param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rs_param.DescriptorTable.NumDescriptorRanges = 1;
    rs_param.DescriptorTable.pDescriptorRanges = &srv_range;
    rs_param.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    rs_desc.NumParameters = 1;
    rs_desc.pParameters = &rs_param;
    rs_desc.NumStaticSamplers = 1;
    rs_desc.pStaticSamplers = sampler_desc;

    hr = create_root_signature(device, &rs_desc, &rs);
    ok(hr == S_OK, "Failed to create root signature, hr %#x.\n", (int)hr);
    return rs;
}

static void dispatch_static_sampler_cs(ID3D12Device *device, ID3D12CommandQueue *queue,
        ID3D12CommandAllocator *allocator, ID3D12GraphicsCommandList *list,
        ID3D12RootSignature *rs, ID3D12PipelineState *pso,
        ID3D12DescriptorHeap *srv_heap, ID3D12Resource *uav_buf, float expected)
{
    static const float constants[3] = { 2.0f, 2.0f, 0.0f };
    struct resource_readback rb;
    float got;

    ID3D12GraphicsCommandList_SetComputeRootSignature(list, rs);
    ID3D12GraphicsCommandList_SetPipelineState(list, pso);
    ID3D12GraphicsCommandList_SetDescriptorHeaps(list, 1, &srv_heap);
    ID3D12GraphicsCommandList_SetComputeRoot32BitConstants(list, 0, 3, constants, 0);
    ID3D12GraphicsCommandList_SetComputeRootUnorderedAccessView(list, 1,
            ID3D12Resource_GetGPUVirtualAddress(uav_buf));
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(list, 2,
            ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(srv_heap));
    ID3D12GraphicsCommandList_Dispatch(list, 1, 1, 1);

    transition_resource_state(list, uav_buf,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
    get_buffer_readback_with_command_list(uav_buf, DXGI_FORMAT_R32_FLOAT, &rb, queue, list);
    got = get_readback_float(&rb, 0, 0);
    ok(got == expected, "Got sampled value %f, expected %f.\n", got, expected);
    release_resource_readback(&rb);

    reset_command_list(list, allocator);
    transition_resource_state(list, uav_buf,
            D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
}

void test_static_sampler_cached_blob(void)
{
    D3D12_COMPUTE_PIPELINE_STATE_DESC cs_desc;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC gs_desc;
    D3D12_ROOT_SIGNATURE_DESC multi_rs_desc;
    D3D12_STATIC_SAMPLER_DESC multi_samplers[3];
    D3D12_STATIC_SAMPLER_DESC samplers[4];
    D3D12_DESCRIPTOR_HEAP_DESC heap_desc;
    ID3D12RootSignature *rs_a, *rs_b, *rs_c, *rs_d, *rs_e, *rs_multi;
    ID3D12PipelineState *pso_a, *pso_b, *pso_c, *pso_d, *pso_e;
    ID3D12PipelineLibrary *pipeline_library;
    ID3DBlob *cs_blob_cold, *gs_blob_cold;
    ID3D12DescriptorHeap *srv_heap;
    struct test_context context;
    ID3D12Resource *tex, *uav_buf;
    size_t serialized_size = 0;
    void *serialized_lib = NULL;
    ID3D12Device1 *device1;
    ID3D12Device *device;
    HRESULT hr;

#include "shaders/descriptors/headers/sampler_rounding.h"
#include "shaders/descriptors/headers/update_descriptor_tables.h"

    memset(samplers, 0, sizeof(samplers));

    samplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[0].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    samplers[0].MaxLOD = 1.0f;
    samplers[0].ShaderRegister = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    samplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samplers[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    samplers[1].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
    samplers[1].MaxLOD = 2.0f;
    samplers[1].ShaderRegister = 0;
    samplers[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    samplers[2].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samplers[2].AddressU = D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
    samplers[2].AddressV = D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
    samplers[2].AddressW = D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
    samplers[2].MaxLOD = 3.0f;
    samplers[2].ShaderRegister = 0;
    samplers[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    samplers[3].Filter = D3D12_FILTER_MINIMUM_MIN_MAG_MIP_LINEAR;
    samplers[3].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[3].MaxLOD = 4.0f;
    samplers[3].ShaderRegister = 0;
    samplers[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    /* Cold run: create root signatures in fixed order [0, 1, 2, 3], then compile pipelines for 0 and 2. */
    if (!(device = create_device()))
    {
        skip("Failed to create device.\n");
        return;
    }

    rs_a = create_static_sampler_cs_root_signature(device, &samplers[0]);
    rs_b = create_static_sampler_cs_root_signature(device, &samplers[1]);
    rs_c = create_static_sampler_ps_root_signature(device, &samplers[2]);
    rs_d = create_static_sampler_ps_root_signature(device, &samplers[3]);

    /* Also exercise a multi-sampler root signature with duplicate static samplers. */
    multi_samplers[0] = samplers[0];
    multi_samplers[0].ShaderRegister = 0;
    multi_samplers[1] = samplers[1];
    multi_samplers[1].ShaderRegister = 1;
    multi_samplers[2] = samplers[0];
    multi_samplers[2].ShaderRegister = 2;
    memset(&multi_rs_desc, 0, sizeof(multi_rs_desc));
    multi_rs_desc.NumStaticSamplers = ARRAY_SIZE(multi_samplers);
    multi_rs_desc.pStaticSamplers = multi_samplers;
    hr = create_root_signature(device, &multi_rs_desc, &rs_multi);
    ok(hr == S_OK, "Failed to create multi-sampler root signature, hr %#x.\n", (int)hr);

    memset(&cs_desc, 0, sizeof(cs_desc));
    cs_desc.pRootSignature = rs_a;
    cs_desc.CS = sampler_rounding_dxbc;
    hr = ID3D12Device_CreateComputePipelineState(device, &cs_desc, &IID_ID3D12PipelineState, (void **)&pso_a);
    ok(hr == S_OK, "Failed to create cold compute PSO A, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineState_GetCachedBlob(pso_a, &cs_blob_cold);
    ok(hr == S_OK, "Failed to get cold compute cached blob, hr %#x.\n", (int)hr);

    init_pipeline_state_desc(&gs_desc, rs_c, DXGI_FORMAT_R8G8B8A8_UNORM, NULL, &update_descriptor_tables_dxbc, NULL);
    hr = ID3D12Device_CreateGraphicsPipelineState(device, &gs_desc, &IID_ID3D12PipelineState, (void **)&pso_c);
    ok(hr == S_OK, "Failed to create cold graphics PSO C, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineState_GetCachedBlob(pso_c, &gs_blob_cold);
    ok(hr == S_OK, "Failed to get cold graphics cached blob, hr %#x.\n", (int)hr);

    if (SUCCEEDED(ID3D12Device_QueryInterface(device, &IID_ID3D12Device1, (void **)&device1)))
    {
        hr = ID3D12Device1_CreatePipelineLibrary(device1, NULL, 0,
                &IID_ID3D12PipelineLibrary, (void **)&pipeline_library);
        ok(hr == S_OK, "Failed to create cold pipeline library, hr %#x.\n", (int)hr);
        hr = ID3D12PipelineLibrary_StorePipeline(pipeline_library, u"CS_A", pso_a);
        ok(hr == S_OK, "Failed to store CS_A, hr %#x.\n", (int)hr);
        hr = ID3D12PipelineLibrary_StorePipeline(pipeline_library, u"GS_C", pso_c);
        ok(hr == S_OK, "Failed to store GS_C, hr %#x.\n", (int)hr);
        serialized_size = ID3D12PipelineLibrary_GetSerializedSize(pipeline_library);
        ok(serialized_size > 0, "Unexpected serialized library size 0.\n");
        serialized_lib = malloc(serialized_size);
        hr = ID3D12PipelineLibrary_Serialize(pipeline_library, serialized_lib, serialized_size);
        ok(hr == S_OK, "Failed to serialize cold pipeline library, hr %#x.\n", (int)hr);
        ID3D12PipelineLibrary_Release(pipeline_library);
        ID3D12Device1_Release(device1);
    }

    ID3D12PipelineState_Release(pso_a);
    ID3D12PipelineState_Release(pso_c);
    ID3D12RootSignature_Release(rs_multi);
    ID3D12RootSignature_Release(rs_a);
    ID3D12RootSignature_Release(rs_b);
    ID3D12RootSignature_Release(rs_c);
    ID3D12RootSignature_Release(rs_d);
    ID3D12Device_Release(device);

    /* Warm run: same root signature order [0, 1, 2, 3], but create pipelines using 1 & 3 BEFORE loading 0 & 2. */
    if (!init_compute_test_context(&context))
    {
        free(serialized_lib);
        ID3D10Blob_Release(cs_blob_cold);
        ID3D10Blob_Release(gs_blob_cold);
        return;
    }
    device = context.device;

    rs_a = create_static_sampler_cs_root_signature(device, &samplers[0]);
    rs_b = create_static_sampler_cs_root_signature(device, &samplers[1]);
    rs_c = create_static_sampler_ps_root_signature(device, &samplers[2]);
    rs_d = create_static_sampler_ps_root_signature(device, &samplers[3]);

    memset(&heap_desc, 0, sizeof(heap_desc));
    heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heap_desc.NumDescriptors = 1;
    heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    hr = ID3D12Device_CreateDescriptorHeap(device, &heap_desc, &IID_ID3D12DescriptorHeap, (void **)&srv_heap);
    ok(hr == S_OK, "Failed to create SRV heap, hr %#x.\n", (int)hr);

    tex = create_default_texture2d(device, 4, 4, 1, 1, DXGI_FORMAT_R32_FLOAT,
            D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    ID3D12Device_CreateShaderResourceView(device, tex, NULL,
            ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(srv_heap));
    uav_buf = create_default_buffer(device, sizeof(float),
            D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    /* Create pipelines for B and D first to perturb lazy embedded-sampler slot assignment. */
    memset(&cs_desc, 0, sizeof(cs_desc));
    cs_desc.pRootSignature = rs_b;
    cs_desc.CS = sampler_rounding_dxbc;
    hr = ID3D12Device_CreateComputePipelineState(device, &cs_desc, &IID_ID3D12PipelineState, (void **)&pso_b);
    ok(hr == S_OK, "Failed to create compute PSO B, hr %#x.\n", (int)hr);

    init_pipeline_state_desc(&gs_desc, rs_d, DXGI_FORMAT_R8G8B8A8_UNORM, NULL, &update_descriptor_tables_dxbc, NULL);
    hr = ID3D12Device_CreateGraphicsPipelineState(device, &gs_desc, &IID_ID3D12PipelineState, (void **)&pso_d);
    ok(hr == S_OK, "Failed to create graphics PSO D, hr %#x.\n", (int)hr);

    /* Load cached PSO A and C via CachedPSO and verify GPU execution uses the expected static sampler. */
    memset(&cs_desc, 0, sizeof(cs_desc));
    cs_desc.pRootSignature = rs_a;
    cs_desc.CS = sampler_rounding_dxbc;
    cs_desc.CachedPSO.pCachedBlob = ID3D10Blob_GetBufferPointer(cs_blob_cold);
    cs_desc.CachedPSO.CachedBlobSizeInBytes = ID3D10Blob_GetBufferSize(cs_blob_cold);
    hr = ID3D12Device_CreateComputePipelineState(device, &cs_desc, &IID_ID3D12PipelineState, (void **)&pso_a);
    ok(hr == S_OK, "Failed to load reordered compute PSO A, hr %#x.\n", (int)hr);

    init_pipeline_state_desc(&gs_desc, rs_c, DXGI_FORMAT_R8G8B8A8_UNORM, NULL, &update_descriptor_tables_dxbc, NULL);
    gs_desc.CachedPSO.pCachedBlob = ID3D10Blob_GetBufferPointer(gs_blob_cold);
    gs_desc.CachedPSO.CachedBlobSizeInBytes = ID3D10Blob_GetBufferSize(gs_blob_cold);
    hr = ID3D12Device_CreateGraphicsPipelineState(device, &gs_desc, &IID_ID3D12PipelineState, (void **)&pso_c);
    ok(hr == S_OK, "Failed to load reordered graphics PSO C, hr %#x.\n", (int)hr);

    dispatch_static_sampler_cs(device, context.queue, context.allocator, context.list,
            rs_a, pso_a, srv_heap, uav_buf, 1.0f);
    dispatch_static_sampler_cs(device, context.queue, context.allocator, context.list,
            rs_b, pso_b, srv_heap, uav_buf, 0.0f);

    /* Destroy PSO A, create a brand-new static sampler E and PSO E, then reload PSO A: slot A must stay pinned. */
    ID3D12PipelineState_Release(pso_a);
    samplers[0].MaxLOD = 9.0f;
    rs_e = create_static_sampler_cs_root_signature(device, &samplers[0]);
    memset(&cs_desc, 0, sizeof(cs_desc));
    cs_desc.pRootSignature = rs_e;
    cs_desc.CS = sampler_rounding_dxbc;
    hr = ID3D12Device_CreateComputePipelineState(device, &cs_desc, &IID_ID3D12PipelineState, (void **)&pso_e);
    ok(hr == S_OK, "Failed to create compute PSO E, hr %#x.\n", (int)hr);

    memset(&cs_desc, 0, sizeof(cs_desc));
    cs_desc.pRootSignature = rs_a;
    cs_desc.CS = sampler_rounding_dxbc;
    cs_desc.CachedPSO.pCachedBlob = ID3D10Blob_GetBufferPointer(cs_blob_cold);
    cs_desc.CachedPSO.CachedBlobSizeInBytes = ID3D10Blob_GetBufferSize(cs_blob_cold);
    hr = ID3D12Device_CreateComputePipelineState(device, &cs_desc, &IID_ID3D12PipelineState, (void **)&pso_a);
    ok(hr == S_OK, "Failed to reload compute PSO A, hr %#x.\n", (int)hr);
    dispatch_static_sampler_cs(device, context.queue, context.allocator, context.list,
            rs_a, pso_a, srv_heap, uav_buf, 1.0f);

    /* Also test loading CS_A and GS_C from serialized ID3D12PipelineLibrary after reordering. */
    if (serialized_lib && SUCCEEDED(ID3D12Device_QueryInterface(device, &IID_ID3D12Device1, (void **)&device1)))
    {
        ID3D12PipelineState *lib_cs, *lib_gs;

        hr = ID3D12Device1_CreatePipelineLibrary(device1, serialized_lib, serialized_size,
                &IID_ID3D12PipelineLibrary, (void **)&pipeline_library);
        ok(hr == S_OK, "Failed to deserialize warm pipeline library, hr %#x.\n", (int)hr);

        memset(&cs_desc, 0, sizeof(cs_desc));
        cs_desc.pRootSignature = rs_a;
        cs_desc.CS = sampler_rounding_dxbc;
        hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library, u"CS_A", &cs_desc,
                &IID_ID3D12PipelineState, (void **)&lib_cs);
        ok(hr == S_OK, "Failed to load CS_A from pipeline library, hr %#x.\n", (int)hr);
        dispatch_static_sampler_cs(device, context.queue, context.allocator, context.list,
                rs_a, lib_cs, srv_heap, uav_buf, 1.0f);
        ID3D12PipelineState_Release(lib_cs);

        init_pipeline_state_desc(&gs_desc, rs_c, DXGI_FORMAT_R8G8B8A8_UNORM, NULL, &update_descriptor_tables_dxbc, NULL);
        hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library, u"GS_C", &gs_desc,
                &IID_ID3D12PipelineState, (void **)&lib_gs);
        ok(hr == S_OK, "Failed to load GS_C from pipeline library, hr %#x.\n", (int)hr);
        ID3D12PipelineState_Release(lib_gs);

        ID3D12PipelineLibrary_Release(pipeline_library);
        ID3D12Device1_Release(device1);
    }

    free(serialized_lib);
    ID3D10Blob_Release(cs_blob_cold);
    ID3D10Blob_Release(gs_blob_cold);
    ID3D12Resource_Release(uav_buf);
    ID3D12Resource_Release(tex);
    ID3D12DescriptorHeap_Release(srv_heap);
    ID3D12PipelineState_Release(pso_a);
    ID3D12PipelineState_Release(pso_b);
    ID3D12PipelineState_Release(pso_c);
    ID3D12PipelineState_Release(pso_d);
    ID3D12PipelineState_Release(pso_e);
    ID3D12RootSignature_Release(rs_a);
    ID3D12RootSignature_Release(rs_b);
    ID3D12RootSignature_Release(rs_c);
    ID3D12RootSignature_Release(rs_d);
    ID3D12RootSignature_Release(rs_e);
    destroy_test_context(&context);
}

void test_pipeline_library(void)
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC graphics_desc;
    D3D12_COMPUTE_PIPELINE_STATE_DESC compute_desc;
    D3D12_ROOT_SIGNATURE_DESC root_signature_desc;
    ID3D12PipelineLibrary *pipeline_library;
    ID3D12RootSignature *root_signature;
    unsigned int reference_refcount;
    struct test_context context;
    ID3D12PipelineState *state3;
    ID3D12PipelineState *state2;
    ID3D12PipelineState *state;
    size_t serialized_size;
    ID3D12Device1 *device1;
    void *serialized_data;
    ID3D12Device *device;
    ID3D12Fence *fence;
    HRESULT hr;

#if 0
    [numthreads(1,1,1)]
    void main() { }
#endif
    static const DWORD cs_dxbc[] =
    {
        0x43425844, 0x1acc3ad0, 0x71c7b057, 0xc72c4306, 0xf432cb57, 0x00000001, 0x00000074, 0x00000003, 
        0x0000002c, 0x0000003c, 0x0000004c, 0x4e475349, 0x00000008, 0x00000000, 0x00000008, 0x4e47534f, 
        0x00000008, 0x00000000, 0x00000008, 0x58454853, 0x00000020, 0x00050050, 0x00000008, 0x0100086a, 
        0x0400009b, 0x00000001, 0x00000001, 0x00000001, 0x0100003e,
    };

#if 0
    float4 main() : SV_POSITION {
            return float4(0.0f, 0.0f, 0.0f, 0.0f);
    }
#endif
    static const DWORD vs_dxbc[] =
    {
        0x43425844, 0xae39b246, 0xddd05b5a, 0x5057a6a2, 0x034461ee, 0x00000001, 0x000000b8, 0x00000003, 
        0x0000002c, 0x0000003c, 0x00000070, 0x4e475349, 0x00000008, 0x00000000, 0x00000008, 0x4e47534f, 
        0x0000002c, 0x00000001, 0x00000008, 0x00000020, 0x00000000, 0x00000001, 0x00000003, 0x00000000, 
        0x0000000f, 0x505f5653, 0x5449534f, 0x004e4f49, 0x58454853, 0x00000040, 0x00010050, 0x00000010, 
        0x0100086a, 0x04000067, 0x001020f2, 0x00000000, 0x00000001, 0x08000036, 0x001020f2, 0x00000000, 
        0x00004002, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0100003e,
    };

#if 0
    float4 main() : SV_TARGET {
            return float4(1.0f, 1.0f, 1.0f, 1.0f);
    }
#endif
    static const DWORD ps_dxbc[] =
    {
        0x43425844, 0x29b14cf3, 0xb991cf90, 0x9e455ffc, 0x4675b046, 0x00000001, 0x000000b4, 0x00000003, 
        0x0000002c, 0x0000003c, 0x00000070, 0x4e475349, 0x00000008, 0x00000000, 0x00000008, 0x4e47534f, 
        0x0000002c, 0x00000001, 0x00000008, 0x00000020, 0x00000000, 0x00000000, 0x00000003, 0x00000000, 
        0x0000000f, 0x545f5653, 0x45475241, 0xabab0054, 0x58454853, 0x0000003c, 0x00000050, 0x0000000f, 
        0x0100086a, 0x03000065, 0x001020f2, 0x00000000, 0x08000036, 0x001020f2, 0x00000000, 0x00004002, 
        0x3f800000, 0x3f800000, 0x3f800000, 0x3f800000, 0x0100003e,
    };

    const WCHAR *graphics_name = u"GRAPHICS";
    const WCHAR *compute_name  = u"COMPUTE";

    if (!init_test_context(&context, NULL))
        return;

    device = context.device;

    if (FAILED(hr = ID3D12Device_QueryInterface(device, &IID_ID3D12Device1, (void**)&device1)))
    {
        skip("ID3D12Device1 not available.\n");
        return;
    }

    /* Test adding pipelines to an empty pipeline library */
    hr = ID3D12Device1_CreatePipelineLibrary(device1, NULL, 0, &IID_ID3D12PipelineLibrary, (void**)&pipeline_library);
    ok(hr == S_OK, "Failed to create pipeline library, hr %#x.\n", (int)hr);

    /* ppData == NULL means a query */
    hr = ID3D12Device1_CreatePipelineLibrary(device1, NULL, 0, NULL, NULL);
    ok(hr == S_FALSE, "Failed to query pipeline library, hr %#x.\n", (int)hr);

    memset(&root_signature_desc, 0, sizeof(root_signature_desc));
    hr = create_root_signature(device, &root_signature_desc, &root_signature);
    ok(hr == S_OK, "Failed to create root signature, hr %#x.\n", (int)hr);

    memset(&compute_desc, 0, sizeof(compute_desc));
    compute_desc.pRootSignature = root_signature;
    compute_desc.CS.pShaderBytecode = cs_dxbc;
    compute_desc.CS.BytecodeLength = sizeof(cs_dxbc);

    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    hr = ID3D12Device_CreateComputePipelineState(device,
            &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to create compute pipeline, hr %#x.\n", (int)hr);

    hr = ID3D12PipelineLibrary_StorePipeline(pipeline_library, compute_name, state);
    ok(hr == S_OK, "Failed to store compute pipeline, hr %x.\n", (int)hr);

    ID3D12PipelineState_Release(state);

    memset(&graphics_desc, 0, sizeof(graphics_desc));
    graphics_desc.pRootSignature = root_signature;
    graphics_desc.VS.pShaderBytecode = vs_dxbc;
    graphics_desc.VS.BytecodeLength = sizeof(vs_dxbc);
    graphics_desc.PS.pShaderBytecode = ps_dxbc;
    graphics_desc.PS.BytecodeLength = sizeof(ps_dxbc);
    graphics_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    graphics_desc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
    graphics_desc.RasterizerState.FrontCounterClockwise = true;
    graphics_desc.SampleMask = 0x1;
    graphics_desc.SampleDesc.Count = 1;
    graphics_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    graphics_desc.NumRenderTargets = 1;
    graphics_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;

    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    hr = ID3D12Device_CreateGraphicsPipelineState(device,
            &graphics_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to create graphics pipeline, hr %#x.\n", (int)hr);

    hr = ID3D12PipelineLibrary_StorePipeline(pipeline_library, graphics_name, state);
    ok(hr == S_OK, "Failed to store graphics pipeline, hr %x.\n", (int)hr);

    /* Try to load PSO after a Store. Verify that we have a ref-count. */
    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library, graphics_name, &graphics_desc,
            &IID_ID3D12PipelineState, (void**)&state2);
    ok(hr == S_OK, "Failed to load graphics pipeline, hr %x.\n", (int)hr);
    ok(state == state2, "Resulting PSOs must point to same object.\n");
    ok(get_refcount(state2) == 2, "Refcount %u != 2.\n", get_refcount(state2));

    hr = ID3D12PipelineLibrary_StorePipeline(pipeline_library, compute_name, state);
    ok(hr == E_INVALIDARG, "Storing pipeline with already existing name succeeded, hr %x.\n", (int)hr);

    ID3D12PipelineState_Release(state);
    ID3D12PipelineState_Release(state2);

    /* Test looking up pipelines in a new pipeline library */
    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to load compute pipeline from pipeline library, hr %#x.\n", (int)hr);
    ID3D12PipelineState_Release(state);

    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to load graphics pipeline from pipeline library, hr %#x.\n", (int)hr);
    ID3D12PipelineState_Release(state);

    /* Verify that modifying a PSO description must be invalidated by runtime. */
    graphics_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected result, hr %#x.\n", (int)hr);
    graphics_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

    serialized_size = ID3D12PipelineLibrary_GetSerializedSize(pipeline_library);
    ok(serialized_size > 0, "Serialized size for pipeline library is 0.\n");

    serialized_data = malloc(serialized_size);
    hr = ID3D12PipelineLibrary_Serialize(pipeline_library, serialized_data, serialized_size - 1);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    hr = ID3D12PipelineLibrary_Serialize(pipeline_library, serialized_data, serialized_size);
    ok(hr == S_OK, "Failed to serialize pipeline library, hr %#x.\n", (int)hr);

    ID3D12PipelineLibrary_Release(pipeline_library);

    /* Test deserializing a pipeline library */
    hr = ID3D12Device1_CreatePipelineLibrary(device1, serialized_data,
            serialized_size, &IID_ID3D12PipelineLibrary, (void**)&pipeline_library);
    ok(hr == S_OK, "Failed to create pipeline library, hr %#x.\n", (int)hr);

    /* Verify that PSO library must internally ref-count a unique PSO. */
    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to load graphics pipeline from pipeline library, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state2);
    ok(hr == S_OK, "Failed to load graphics pipeline from pipeline library, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineLibrary_LoadGraphicsPipeline(pipeline_library,
            graphics_name, &graphics_desc, &IID_ID3D12PipelineState, (void**)&state3);
    ok(hr == S_OK, "Failed to load graphics pipeline from pipeline library, hr %#x.\n", (int)hr);

    ok(state == state2 && state == state3, "Resulting PSOs must point to same object.\n");
    ok(get_refcount(state) == 3, "Refcount %u != 3.\n", get_refcount(state));
    ok(get_refcount(state2) == 3, "Refcount %u != 3.\n", get_refcount(state2));
    ok(get_refcount(state3) == 3, "Refcount %u != 3.\n", get_refcount(state3));
    ID3D12PipelineState_Release(state);
    ID3D12PipelineState_Release(state2);
    ID3D12PipelineState_Release(state3);

    reference_refcount = get_refcount(context.device);

    /* Verify that PSO library must internally ref-count a unique PSO. */
    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == S_OK, "Failed to load compute pipeline from pipeline library, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state2);
    ok(hr == S_OK, "Failed to load compute pipeline from pipeline library, hr %#x.\n", (int)hr);
    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state3);
    ok(hr == S_OK, "Failed to load compute pipeline from pipeline library, hr %#x.\n", (int)hr);

    ok(get_refcount(context.device) == reference_refcount + 1, "Refcount %u != %u\n", get_refcount(context.device), reference_refcount + 1);
    ID3D12Device_CreateFence(context.device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void**)&fence);
    ok(get_refcount(context.device) == reference_refcount + 2, "Refcount %u != %u\n", get_refcount(context.device), reference_refcount + 2);

    ID3D12PipelineState_SetPrivateDataInterface(state, &IID_ID3D12Fence, (const IUnknown *)fence);
    ok(get_refcount(fence) == 2, "Refcount %u != 2.\n", get_refcount(fence));

    ok(state == state2 && state == state3, "Resulting PSOs must point to same object.\n");
    ok(state && get_refcount(state) == 3, "Refcount %u != 3.\n", get_refcount(state));
    ok(state2 && get_refcount(state2) == 3, "Refcount %u != 3.\n", get_refcount(state2));
    ok(state3 && get_refcount(state3) == 3, "Refcount %u != 3.\n", get_refcount(state3));
    ID3D12PipelineState_Release(state);
    ID3D12PipelineState_Release(state2);
    ok(get_refcount(fence) == 2, "Refcount %u != 2.\n", get_refcount(fence));
    ok(get_refcount(context.device) == reference_refcount + 2, "Refcount %u != %u\n",
            get_refcount(context.device), reference_refcount + 2);
    ok(ID3D12PipelineState_Release(state3) == 0, "Refcount did not hit 0.\n");
    /* Releasing the last public reference does not release private data. */
    ok(get_refcount(fence) == 2, "Refcount %u != 2.\n", get_refcount(fence));
    /* Device ref count does release however ... */
    ok(get_refcount(context.device) == reference_refcount + 1, "Refcount %u != %u\n",
            get_refcount(context.device), reference_refcount + 1);

    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
        compute_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state2);
    /* Device ref count increases here again. */
    ok(get_refcount(context.device) == reference_refcount + 2, "Refcount %u != %u\n",
            get_refcount(context.device), reference_refcount + 2);
    ok(hr == S_OK, "Failed to load compute pipeline from pipeline library, hr %#x.\n", (int)hr);
    ok(state == state2, "Reloading dead PSO must point to same object.\n");
    ID3D12PipelineState_Release(state2);

    hr = ID3D12PipelineLibrary_LoadComputePipeline(pipeline_library,
            graphics_name, &compute_desc, &IID_ID3D12PipelineState, (void**)&state);
    ok(hr == E_INVALIDARG, "Unexpected hr %#x.\n", (int)hr);

    if (SUCCEEDED(hr))
        ID3D12PipelineState_Release(state);

    ID3D12PipelineLibrary_Release(pipeline_library);
    /* This should release the fence reference. */
    ok(get_refcount(fence) == 1, "Refcount %u != 1.\n", get_refcount(fence));
    ID3D12Fence_Release(fence);

    free(serialized_data);
    ID3D12RootSignature_Release(root_signature);
    ID3D12Device1_Release(device1);
    destroy_test_context(&context);
}

