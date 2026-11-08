// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include <moltensearch/accelerator.h>
#include <moltensearch/kernel.h>


using namespace moltensearch;


TEST_CASE("Create accelerator and print name", "[accelerator]")
{
    hardware_accelerator gpu0(/*max_threads=*/1, /*capacity=*/1);
    std::cout << gpu0.name() << std::endl;
}


TEST_CASE("Create kernel", "[accelerator]")
{
    auto device_ptr =
        native::make_device("build/moltensearch.spvlib", /*max_threads=*/0, /*capacity=*/1);
    auto kernel_ptr = native::make_kernel(device_ptr, "add_f32");
    std::cout << native::kernel_name(kernel_ptr) << std::endl;
}
