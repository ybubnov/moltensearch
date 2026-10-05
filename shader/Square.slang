// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

[require(SPV_KHR_bfloat16)]

struct Params {
    StructuredBuffer<int> input;
    RWStructuredBuffer<int> output;
};

ParameterBlock<Params> params;

[numthreads(1, 1, 1)]
void Main(uint3 threadId : SV_DispatchThreadID)
{
    params.output[threadId.x] = params.input[threadId.x] * params.input[threadId.x];
}
