// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

import tensor;

[require(SPV_KHR_bfloat16)]

[vk::constant_id(0)] const uint threads_per_threadgroup_x = 1;
[vk::constant_id(1)] const uint threads_per_threadgroup_y = 1;
[vk::constant_id(2)] const uint threads_per_threadgroup_z = 1;

struct Params<T> {
    RWTensor<T, 2> output;
    Tensor<T, 2> input1;
    Tensor<T, 2> input2;
};

ParameterBlock<Params<float32_t>> params;

[numthreads(threads_per_threadgroup_x, threads_per_threadgroup_y, threads_per_threadgroup_z)]
void Main(uint3 group: SV_GroupID, uint3 thread: SV_GroupThreadID)
{
    let row_size = params.input1.size(0);
    let dim_size = params.input1.size(1);
    let i = group.y * threads_per_threadgroup_y + thread.y;
    let k = group.x * threads_per_threadgroup_x + thread.x;

    if (i < row_size && k < dim_size) {
        let result = params.input1[{i, k}] + params.input2[{i, k}];
        params.output.set({i, k}, result);
    }
}
