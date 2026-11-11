// vi: set filetype=cpp :
//
// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

export struct TensorAccessor<let N : uint> {
    uint sizes[N];
    uint strides[N];
    uint offsets[N];

    uint
    position(uint[N] indices)
    {
        uint pos = 0;
        for (uint dim = 0; dim < N; dim++) {
            pos += strides[dim] * indices[dim] + offsets[dim];
        }
        return pos;
    }
};

export struct Tensor<T, let N : uint> {
    ConstantBuffer<TensorAccessor<N>> accessor;
    StructuredBuffer<T> data;

    __subscript(uint[N] indices) -> T
    {
        get { return data[accessor.position(indices)]; }
    }

    uint size(uint dim)
    {
        return accessor.sizes[dim];
    }
};

export struct RWTensor<T, let N : uint> {
    ConstantBuffer<TensorAccessor<N>> accessor;
    RWStructuredBuffer<T> data;

    __subscript(uint[N] indices) -> T
    {
        ref { return data[accessor.position(indices)]; }
    }

    void set(uint[N] indices, T value)
    {
        data[accessor.position(indices)] = value;
    }
};
