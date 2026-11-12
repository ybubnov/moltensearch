// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <moltensearch/turboquant.h>

#include "turboquant.h"


namespace moltensearch {


std::unordered_map<
    turboquant_mse::codebook_key_type,
    turboquant_mse::codebook_value_type,
    turboquant_mse::codebook_key_hash>
    turboquant_mse::codebooks;


std::tuple<FloatTensor, FloatTensor>
turboquant_mse::generate_codebook(
    std::size_t dim, std::size_t bits, std::size_t max_iter, double tol
)
{
    auto [c, b] = detail::generate_turboquant_codebook(dim, bits, max_iter, tol);

    return std::make_tuple(
        FloatTensor(c.begin(), c.end(), random_memory_allocator<float>()),
        FloatTensor(b.begin(), b.end(), random_memory_allocator<float>())
    );
}


} // namespace moltensearch
