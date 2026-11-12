// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <tuple>

#include <moltensearch/tensor.h>


namespace moltensearch {


/// TurboQuant optimized for MSE (Algorithm 1).
///
/// Quantize: y = Π·(x/||x||), then find nearest centroid per coordinate.
/// Dequantize: look up centroids, rotate back, rescale by ||x||.
struct turboquant_mse {
    FloatTensor centroids;
    FloatTensor boundaries;

    turboquant_mse(std::size_t dim, std::size_t bits);

    static std::tuple<FloatTensor, FloatTensor>
    generate_codebook(
        std::size_t dim, std::size_t bits, std::size_t max_iter = 1000, double tol = 1e-12
    );
};


struct turboquant_prod {};


} // namespace moltensearch
