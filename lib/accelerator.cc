// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <format>

#include <rapidhash.h>

#include <moltensearch/accelerator.h>
#include <moltensearch/kernel.h>
#include <moltensearch/kernel_thread.h>

#include "vulkan_impl.h"


namespace moltensearch {


std::size_t
_StringHash::operator()(const void* s, std::size_t len) const noexcept
{
    return rapidhash(s, len);
}


hardware_accelerator::hardware_accelerator(
    const std::filesystem::path& path, std::size_t max_threads, std::size_t thread_capacity
)
: _M_device(native::make_device(path, max_threads, thread_capacity)),
  _M_kernels(std::make_shared<kernel_container_type>(/*bucket_size=*/128)),
  _M_thread(std::make_shared<recursive_kernel_thread>(_M_device, max_threads, thread_capacity))
{}


hardware_accelerator::hardware_accelerator(std::size_t max_threads, std::size_t thread_capacity)
: hardware_accelerator("build/moltensearch.spvlib", max_threads, thread_capacity)
{}


std::size_t
hardware_accelerator::max_buffer_size() const
{
    return native::max_buffer_size(_M_device);
}


std::shared_ptr<kernel_thread>
hardware_accelerator::get_this_thread()
{
    return _M_thread->get_this_thread();
}


native::shared_device
hardware_accelerator::get_native_device()
{
    return _M_device;
}


hardware_accelerator::allocator_type
hardware_accelerator::get_allocator() const
{
    return _M_thread->get_allocator();
}


void
hardware_accelerator::set_allocator(hardware_accelerator::allocator_type alloc)
{
    _M_thread->set_allocator(alloc);
}


std::string
hardware_accelerator::name() const
{
    return native::device_name(_M_device);
}


const basic_kernel&
hardware_accelerator::load(const std::string& name)
{
    if (auto it = _M_kernels->find(name); it != _M_kernels->end()) {
        return it->second;
    }

    auto native_kernel = native::make_kernel(_M_device, name);

    _M_kernels->insert_or_assign(name, basic_kernel(native_kernel, *this));
    return _M_kernels->at(name);
}


const basic_kernel&
hardware_accelerator::load(const std::string& name, const std::string& type)
{
    return load(std::format("{}_{}", name, type));
}


} // namespace moltensearch
