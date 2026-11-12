// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <cmath>

#include <gcem.hpp>

#include <moltensearch/turboquant.h>


namespace moltensearch {


std::tuple<FloatTensor, FloatTensor>
turboquant_mse::generate_codebook(
    std::size_t dim, std::size_t bits, std::size_t max_iter, double tol
)
{
    const auto a = 0.5 * (dim - 1);
    const std::size_t n = 1 << bits;

    auto centroids = empty<double>({n});
    auto boundaries = empty<double>({n + 1});

    // Initialize equally spaced quantiles of Beta(a3, a3), so each cell gets
    // an equal shape of f^(1/3) -> Beta((a+2)/3, (a+2)/3).
    const double a3 = (a + 2.0) / 3.0;
    boundaries[0] = 0.0;
    boundaries[n] = 1.0;
    for (std::size_t i = 1; i < n; ++i) {
        boundaries[i] = gcem::incomplete_beta_inv(a3, a3, double(i) / n);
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

        double max_abs_err = 0.0;
        for (std::size_t i = 1; i < n; ++i) {
            const auto tn = 0.5 * (centroids[i - 1] + centroids[i]);
            max_abs_err = std::fmax(max_abs_err, std::fabs(tn - boundaries[i]));
            boundaries[i] = tn;
        }
        if (max_abs_err < tol) {
            break;
        }
    }

    auto centroids_float = empty<float>({n});
    auto boundaries_float = empty<float>({n + 1});
    boundaries_float[n] = 1.0f;

    for (std::size_t i = 0; i < n; ++i) {
        centroids_float[i] = static_cast<float>(2.0 * centroids[i] - 1.0);
        boundaries_float[i] = static_cast<float>(2.0 * boundaries[i] - 1.0);
    }

    return std::make_tuple(centroids_float, boundaries_float);
}


} // namespace moltensearch
