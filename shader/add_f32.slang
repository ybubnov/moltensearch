// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

[require(SPV_KHR_bfloat16)]

[vk::constant_id(0)] const uint threads_per_threadgroup_x = 1;
[vk::constant_id(1)] const uint threads_per_threadgroup_y = 1;
[vk::constant_id(2)] const uint threads_per_threadgroup_z = 1;

struct TensorAccessor<let N : uint> {
    uint sizes[N];
    uint strides[N];
    uint offsets[N];
};

struct Tensor<T, let N : uint> {
    ConstantBuffer<TensorAccessor<N>> accessor;
    StructuredBuffer<T> data;
};

struct RWTensor<T, let N : uint> {
    ConstantBuffer<TensorAccessor<N>> accessor;
    RWStructuredBuffer<T> data;
};

struct Params<T> {
    RWTensor<T, 2> output;
    Tensor<T, 2> input1;
    Tensor<T, 2> input2;
};

ParameterBlock<Params<float32_t>> params;

[numthreads(threads_per_threadgroup_x, threads_per_threadgroup_y, threads_per_threadgroup_z)]
void Main(uint3 group: SV_GroupID, uint3 thread: SV_GroupThreadID)
{
    uint i = group.x * threads_per_threadgroup_x + thread.x;
    uint j = group.y * threads_per_threadgroup_y + thread.y;

    uint xo = i * params.output.accessor.strides[0] + j * params.output.accessor.strides[1];
    uint x1 = i * params.input1.accessor.strides[0] + j * params.input1.accessor.strides[1];
    uint x2 = i * params.input2.accessor.strides[0] + j * params.input2.accessor.strides[1];

    params.output.data[xo] = params.input1.data[x1] + params.input2.data[x2];
}
