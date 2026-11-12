// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <catch2/catch_test_macros.hpp>

#include <moltensearch/turboquant.h>


using namespace moltensearch;


TEST_CASE("TurboQuant generate coodebook", "[turboquant]")
{
    auto [centroids, boundaries] = turboquant_mse::generate_codebook(128, 4);

    std::cout << centroids << std::endl;
    std::cout << boundaries << std::endl;
}
