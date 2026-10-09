// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2025 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <format>

#include <moltensearch/accelerator.h>
#include <moltensearch/dtype.h>
#include <moltensearch/kernel.h>
#include <moltensearch/tensor/expected.h>
#include <moltensearch/tensor/future.h>


namespace moltensearch {
namespace kernel {


template <typename T> class add {
private:
    binary_kernel_wrapper<T> _M_kernel;

public:
    add(hardware_accelerator& gpu)
    : _M_kernel(gpu.load<T>("shader/add"))
    {}

    template <immutable_tensor_t<T> Input1, immutable_tensor_t<T> Input2>
    auto
    operator()(Input1 input1, Input2 input2)
        requires(Input1::dim() > 1 && Input1::dim() == Input2::dim())
    {
        return _M_kernel(input1, input2);
    }
};


} // namespace kernel
} // namespace moltensearch
