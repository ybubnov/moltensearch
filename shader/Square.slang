// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

[require(SPV_KHR_bfloat16)]

[[vk::binding(0, 0)]] RWStructuredBuffer<int> InBuffer;
[[vk::binding(1, 0)]] RWStructuredBuffer<int> OutBuffer;

[numthreads(1, 1, 1)]
void Main(uint3 threadId : SV_DispatchThreadID)
{
	OutBuffer[threadId.x] = InBuffer[threadId.x] * InBuffer[threadId.x];
}
