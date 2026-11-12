// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE
//
// Internal header: Lloyd-Max codebook algorithm. Only depends on gcem and STL.
// Included by both lib/turboquant.cc (library) and cmake/turboquant.cc (generator).

#pragma once

#include <gcem.hpp>

#include <cmath>
#include <cstddef>
#include <vector>


namespace moltensearch {
namespace detail {


// Computes the Lloyd-Max optimal scalar quantization codebook for coordinates of a unit vector
// in R^dim after a random rotation.  Each coordinate follows Beta((dim-1)/2, (dim-1)/2) on [0, 1];
// centroids and boundaries are mapped to [-1, 1] on return.
//
// All incomplete-beta calls use double to avoid catastrophic cancellation for large dim (e.g.
// dim=4096 gives a=2047.5, where float precision fails).
inline std::pair<std::vector<float>, std::vector<float>>
generate_turboquant_codebook(std::size_t dim, std::size_t bits, std::size_t max_iter, double tol)
{
    const double a = 0.5 * (dim - 1);
    const std::size_t n = std::size_t{1} << bits;
    const double a3 = (a + 2.0) / 3.0;

    std::vector<double> centroids(n), boundaries(n + 1);
    boundaries[0] = 0.0;
    boundaries[n] = 1.0;

    // High-resolution init: quantiles of Beta((a+2)/3, (a+2)/3).
    for (std::size_t i = 1; i < n; ++i) {
        boundaries[i] = gcem::incomplete_beta_inv(a3, a3, double(i) / double(n));
    }

    // Symmetric Lloyd-Max: solve the lower half [0, 0.5], mirror the rest.
    const std::size_t h = n / 2;
    for (std::size_t it = 0; it < max_iter; ++it) {
        for (std::size_t i = 0; i < h; ++i) {
            const double moment1 = gcem::incomplete_beta(a + 1.0, a, boundaries[i + 1]) -
                                   gcem::incomplete_beta(a + 1.0, a, boundaries[i]);
            const double moment0 = gcem::incomplete_beta(a, a, boundaries[i + 1]) -
                                   gcem::incomplete_beta(a, a, boundaries[i]);
            centroids[i] = 0.5 * moment1 / moment0;
        }
        for (std::size_t i = 0; i < h; ++i) {
            centroids[n - 1 - i] = 1.0 - centroids[i];
        }

        double max_abs_err = 0.0;
        for (std::size_t i = 1; i < n; ++i) {
            const double tn = 0.5 * (centroids[i - 1] + centroids[i]);
            max_abs_err = std::fmax(max_abs_err, std::fabs(tn - boundaries[i]));
            boundaries[i] = tn;
        }
        if (max_abs_err < tol) {
            break;
        }
    }

    // Map [0, 1] -> [-1, 1] and narrow to float.
    std::vector<float> centroids_float(n), boundaries_float(n + 1);
    for (std::size_t i = 0; i < n; ++i) {
        centroids_float[i] = static_cast<float>(2.0 * centroids[i] - 1.0);
        boundaries_float[i] = static_cast<float>(2.0 * boundaries[i] - 1.0);
    }
    boundaries_float[n] = 1.0f;
    return {centroids_float, boundaries_float};
}


} // namespace detail
} // namespace moltensearch
