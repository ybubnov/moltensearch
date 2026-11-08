// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <filesystem>
#include <functional>
#include <iostream>
#include <list>
#include <mutex>
#include <unordered_map>

#include <vulkan/vulkan.hpp>
#include <vulkan/vulkan_shared.hpp>

#include <moltensearch/native.h>


namespace moltensearch {
namespace native {


template <typename VulkanType>
using vulkan_ptr = vk::UniqueHandle<VulkanType, vk::detail::DispatchLoaderStatic>;


struct buffer {
    using deleter_type = std::function<void(buffer* p)>;

    shared_device device;
    vulkan_ptr<vk::DeviceMemory> mem;
    vulkan_ptr<vk::Buffer> ptr;
    vk::BufferUsageFlags usage;
    std::size_t size;
    void* mapped;

    buffer()
    : device(),
      mem(),
      ptr(),
      usage(),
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
make_buffer(const shared_device& device, std::size_t size, vk::BufferUsageFlags usage);


struct device {
    uint32_t queue_family_index;
    vulkan_ptr<vk::Instance> instance;
    vk::PhysicalDevice physical_device;
    vk::SharedHandle<vk::Device> ptr;
    vulkan_ptr<vk::PipelineCache> cache;
    vulkan_ptr<vk::CommandPool> command_pool;
    vulkan_ptr<vk::DescriptorPool> storage_pool;
    std::mutex storage_mu;
    std::unordered_map<std::string, std::vector<char>> lib;

    device()
    : queue_family_index(~0),
      instance(),
      physical_device(),
      ptr(),
      cache(),
      command_pool(),
      storage_pool(),
      storage_mu(),
      lib()
    {}
};


struct kernel {
    std::string name;
    vulkan_ptr<vk::ShaderModule> function;
    vulkan_ptr<vk::DescriptorSetLayout> threadgroup_layout;
    vulkan_ptr<vk::DescriptorSetLayout> descriptors_layout;
    vulkan_ptr<vk::PipelineLayout> pipeline_layout;
    std::unordered_map<uint3, vk::SharedHandle<vk::Pipeline>> pipelines;

    kernel()
    : name(),
      function(),
      threadgroup_layout(),
      descriptors_layout(),
      pipeline_layout(),
      pipelines()
    {}
};


shared_kernel
make_kernel(const shared_device& device, const std::string& name);


vk::SharedHandle<vk::Pipeline>
make_pipeline(
    const shared_device& device, const shared_kernel& kernel, const uint3& threadgroup_size
);


} // namespace native
} // namespace moltensearch
