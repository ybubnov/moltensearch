// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <memory>
#include <string>


namespace moltensearch {
namespace native {


struct buffer;
using shared_buffer = std::shared_ptr<buffer>;

void*
data(const shared_buffer& buffer);


std::size_t
size(const shared_buffer& buffer);


struct device;
using shared_device = std::shared_ptr<device>;


std::string
name(const shared_device& device);


struct kernel;
using shared_kernel = std::shared_ptr<kernel>;


} // namespace native
} // namespace moltensearch
