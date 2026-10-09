// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <filesystem>
#include <functional>
#include <iostream>
#include <list>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_shared.hpp>

#include <moltensearch/native.h>


namespace moltensearch {
namespace native {


template <typename VulkanType>
using vulkan_ptr = vk::UniqueHandle<VulkanType, vk::detail::DispatchLoaderStatic>;


struct buffer {
    using deleter_type = std::function<void(buffer* p)>;

    vk::SharedHandle<vk::Device> device;
    vulkan_ptr<vk::DeviceMemory> mem;
    vulkan_ptr<vk::Buffer> ptr;
    std::size_t size;
    void* mapped;

    buffer()
    : device(),
      mem(),
      ptr(),
      size(0),
      mapped(nullptr)
    {}
};


struct buffer_deleter {
    std::list<buffer::deleter_type> deleters;

    buffer_deleter()
    : deleters()
    {}

    buffer_deleter(buffer::deleter_type deleter)
    : deleters({deleter})
    {}

    void
    invoke_before_destroy(buffer::deleter_type&& deleter)
    {
        deleters.push_back(std::move(deleter));
    }

    void
    operator()(buffer* b)
    {
        for (auto& deleter : deleters) {
            deleter(b);
        }

        undeclare_mapped(b);
        b->device = {};
        b->mem = {};
        b->ptr = {};
        b->size = 0;
        delete b;
    }
};


shared_buffer
make_buffer(const shared_device& device, std::size_t size);


// shared_buffer
// make_buffer(std::size_t size, buffer::deleter_type deleter);


struct device {
    uint32_t queue_family_index;
    vk::SharedHandle<vk::Instance> instance;
    vk::PhysicalDevice physical_device;
    vk::SharedHandle<vk::Device> ptr;
    vulkan_ptr<vk::PipelineCache> cache;
    vulkan_ptr<vk::CommandPool> command_pool;
    // TODO: create multiple pools per maximum number of frames and allocate them on-demand
    // for each uncommitted queue. Once queue is committed, consider releasing a pool.
    vulkan_ptr<vk::DescriptorPool> descriptor_pool;

    device()
    : queue_family_index(~0),
      instance(),
      physical_device(),
      ptr(),
      cache(),
      command_pool()
    {}
};


struct kernel {
    std::string name;
    vulkan_ptr<vk::ShaderModule> function;
    vulkan_ptr<vk::DescriptorSetLayout> descriptors_layout;
    vulkan_ptr<vk::PipelineLayout> pipeline_layout;
    vulkan_ptr<vk::Pipeline> pipeline;

    kernel()
    : name(),
      function(),
      descriptors_layout(),
      pipeline_layout(),
      pipeline()
    {}
};


shared_kernel
make_kernel(const shared_device& device, const std::string& name);


} // namespace native
} // namespace moltensearch
