// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

[require(SPV_KHR_bfloat16)]

[vk::constant_id(0)] const uint threads_per_threadgroup_x = 1;
[vk::constant_id(1)] const uint threads_per_threadgroup_y = 1;
[vk::constant_id(2)] const uint threads_per_threadgroup_z = 1;

struct Params {
    RWStructuredBuffer<float32_t> output;
    StructuredBuffer<float32_t> input1;
    StructuredBuffer<float32_t> input2;
};

ParameterBlock<Params> params;

[numthreads(threads_per_threadgroup_x, threads_per_threadgroup_y, threads_per_threadgroup_z)]
void Main(uint3 group: SV_GroupID, uint3 thread: SV_GroupThreadID)
{
    uint i = group.x * threads_per_threadgroup_x + thread.x;
    uint j = group.y * threads_per_threadgroup_y + thread.y;

    // TODO: take the sizes from tensor layout.
    uint x = i * threads_per_threadgroup_y + j;
    params.output[x] = params.input1[x] + params.input2[x];
}
