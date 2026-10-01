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
    // hardware_accelerator gpu0("", 1);
    auto gpu0 = native::make_device();
    std::cout << native::device_name(gpu0) << std::endl;
}
