// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>


namespace moltensearch {
namespace native {


/// The thread execution width of a threadgroup.
struct uint3 {
    uint32_t x, y, z;
};


constexpr bool
operator==(const uint3& lhs, const uint3& rhs)
{
    return (lhs.x == rhs.x) && (lhs.y == rhs.y) && (lhs.z == rhs.z);
}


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
make_device(const std::filesystem::path& path, std::size_t max_threads, std::size_t capacity);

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


namespace std {


template <> struct hash<moltensearch::native::uint3> {
    using argument_type = moltensearch::native::uint3;

    size_t
    operator()(const argument_type& argument) const noexcept
    {
        size_t seed = 0;
        hash_combine(seed, argument.x);
        hash_combine(seed, argument.y);
        hash_combine(seed, argument.z);
        return seed;
    }

    template <typename SizeT, typename T>
    static void
    hash_combine(SizeT& seed, T value) noexcept
    {
        hash<T> make_hash;
        seed ^= make_hash(value) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
    }
};


} // namespace std
