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
    const std::filesystem::path& path, std::size_t thread_capacity
)
: _M_device(native::make_device()),
  _M_kernels(std::make_shared<kernel_container_type>(/*bucket_size=*/128)),
  _M_thread(std::make_shared<recursive_kernel_thread>(_M_device, thread_capacity))
{}


hardware_accelerator::hardware_accelerator(std::size_t thread_capacity)
: _M_device(native::make_device()),
  _M_kernels(std::make_shared<kernel_container_type>(/*bucket_size=*/128)),
  _M_thread(std::make_shared<recursive_kernel_thread>(_M_device, thread_capacity))
{
    /*
    auto make_shared_pointer = [](auto p) {
        using value_type = std::remove_pointer_t<decltype(p)>;
        return std::shared_ptr<value_type>((value_type*)p, [](value_type* ptr) { CFRelease(ptr); });
    };
    */
}


std::size_t
hardware_accelerator::max_buffer_size() const
{
    // return _M_device->ptr->maxBufferLength();
    return 0;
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
    // auto device_name = _M_device->ptr->name();
    // return std::string(device_name->utf8String(), device_name->length());
    return "";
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
