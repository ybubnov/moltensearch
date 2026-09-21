// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <moltensearch/container.h>
#include <moltensearch/tensor/basic.h>
#include <moltensearch/tensor/future.h>
#include <moltensearch/tensor/shared.h>


namespace moltensearch {


template <typename T, std::size_t N, contiguous_container Container> struct tensor_traits {
    using value_type = T;
    using void_container = container_remove_type<Container>::type;
    using container_type = container_rebind<value_type, void_container>::type;
    using type = tensor<value_type, N, container_type>;
    using pointer = shared_tensor_ptr<type>;
    using future = future_tensor<value_type, N>;
};


} // namespace moltensearch
