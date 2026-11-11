// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <cmath>

#include <gcem.hpp>

#include <moltensearch/turboquant.h>


namespace moltensearch {


std::tuple<FloatTensor, FloatTensor>
turboquant_mse::generate_codebook(
    std::size_t dim, std::size_t bits, std::size_t max_iter, float tol
)
{
    const float a = 0.5f * (dim - 1);
    const std::size_t n = 1 << bits;

    std::vector<float> centroids(n), boundaries(n + 1);

    // Initialize equally spaced quantiles of Beta(a3, a3), so each cell gets
    // an equal shape of f^(1/3) -> Beta((a+2)/3, (a+2)/3).
    const float a3 = (a + 2.0) / 3.0;
    boundaries[0] = 0.0;
    boundaries[n] = 1.0;
    for (std::size_t i = 1; i < n; ++i) {
        boundaries[i] = gcem::incomplete_beta_inv(a3, a3, float(i) / n);
    }

    // Symmetric source: solve the lower half [0, 1/2] only, the rest is mirrored.
    const std::size_t h = n / 2;
    for (std::size_t it = 0; it < max_iter; ++it) {
        for (std::size_t i = 0; i < h; ++i) {
            const auto moment1 =
                (gcem::incomplete_beta(a + 1, a, boundaries[i + 1]) -
                 gcem::incomplete_beta(a + 1, a, boundaries[i]));

            const auto moment0 =
                (gcem::incomplete_beta(a, a, boundaries[i + 1]) -
                 gcem::incomplete_beta(a, a, boundaries[i]));

            // Since a = b in this computation, the a/(a+b) equals to 1/2.
            centroids[i] = 0.5 * moment1 / moment0;
        }
        for (std::size_t i = 0; i < h; ++i) {
            centroids[n - 1 - i] = 1.0 - centroids[i];
        }

        float delta = 0.0f;
        for (std::size_t i = 1; i < n; ++i) {
            const auto tn = 0.5 * (centroids[i - 1] + centroids[i]);
            delta = std::fmax(delta, std::fabs(tn - boundaries[i]));
            boundaries[i] = tn;
        }
        if (delta < tol) {
            break;
        }
    }

    for (int i = 0; i < n; ++i) {
        centroids[i] = 2.0 * centroids[i] - 1.0;
        if (i >= 1) {
            boundaries[i] = 2.0 * boundaries[i] - 1.0;
        }
    }

    random_memory_allocator<float> alloc;

    return std::make_tuple(
        FloatTensor({n}, alloc.allocate(centroids.data(), centroids.size())),
        FloatTensor({n}, alloc.allocate(boundaries.data() + 1, boundaries.size() - 1))
    );
}


} // namespace moltensearch
