// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#pragma once

#include <filesystem>
#include <iostream>
#include <list>

#include <vulkan/vulkan.hpp>


namespace moltensearch {
namespace native {


struct buffer {
    using deleter_type = std::function<void(buffer* p)>;

    vk::UniqueHandle<vk::Buffer> ptr;
    vk::UniqueHandle<vk::PhysicalMemory> mem;
    std::size_t size;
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

        // b->ptr->release();
        // b->ptr = nullptr;
        // delete b;
    }
};


shared_buffer
make_buffer(std::size_t size);


// shared_buffer
// make_buffer(std::size_t size, buffer::deleter_type deleter);


struct device {
    uint32_t queue_family_index;
    vk::UniqueHandle<vk::Instance> instance;
    vk::PhysicalDevice physical_device;
    vk::UniqueHandle<vk::Device> ptr;
    vk::UniqueHandle<vk::PipelineCache> cache;
    vk::UniqueHandle<vk::CommandPool> command_pool;
};


shared_device
make_device();


struct kernel {
    std::string name;
    vk::UniqueHandle<vk::ShaderModule> function;
    vk::UniqueHandle<vk::DescriptorSetLayout> descriptors_layout;
    vk::UniqueHandle<vk::PipelineLayout> pipeline_layout;
    vk::UniqueHandle<vk::ComputePipeline> pipeline;
};


shared_kernel
make_kernel(const shared_device& device, const std::string& name);


} // namespace native
} // namespace moltensearch
