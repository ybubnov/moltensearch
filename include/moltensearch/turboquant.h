// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <functional>
#include <tuple>
#include <unordered_map>

#include <moltensearch/tensor.h>


namespace moltensearch {


/// TurboQuant optimized for MSE (Algorithm 1).
///
/// Quantize: y = Π·(x/||x||), then find nearest centroid per coordinate.
/// Dequantize: look up centroids, rotate back, rescale by ||x||.
struct turboquant_mse {
    FloatTensor centroids;
    FloatTensor boundaries;

    using codebook_key_type = std::tuple<std::size_t, std::size_t>;
    using codebook_value_type = std::tuple<FloatTensor, FloatTensor>;

    struct codebook_key_hash {
        std::size_t
        operator()(const codebook_key_type& k) const noexcept
        {
            std::size_t h = std::hash<std::size_t>{}(std::get<0>(k));
            h ^= std::hash<std::size_t>{}(std::get<1>(k)) + 0x9e3779b9 + (h << 6) + (h >> 2);
            return h;
        }
    };

    // Pre-computed codebooks, populated at startup by generated registrar objects.
    static std::unordered_map<codebook_key_type, codebook_value_type, codebook_key_hash> codebooks;

    static std::tuple<FloatTensor, FloatTensor>
    generate_codebook(
        std::size_t dim, std::size_t bits, std::size_t max_iter = 1000, double tol = 1e-12
    );

    turboquant_mse(std::size_t dim, std::size_t bits);
};


struct turboquant_prod {};


} // namespace moltensearch
