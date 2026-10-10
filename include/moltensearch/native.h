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
data(const shared_buffer& b);


std::size_t
size(const shared_buffer& b);


void
declare_mapped(const shared_buffer& b);


void
undeclare_mapped(const shared_buffer& b);

void
undeclare_mapped(buffer* b);


struct device;
using shared_device = std::shared_ptr<device>;


shared_device
make_device(std::size_t max_threads, std::size_t capacity);

std::string
device_name(const shared_device& device);


std::size_t
max_buffer_size(const shared_device& device);


std::size_t
max_threads_per_threadgroup(const shared_device& device);


struct kernel;
using shared_kernel = std::shared_ptr<kernel>;


shared_kernel
make_kernel(const shared_device& device, const std::string& name);


std::string
kernel_name(const shared_kernel& kernel);


} // namespace native
} // namespace moltensearch
