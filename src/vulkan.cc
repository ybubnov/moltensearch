// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <algorithm>
#include <format>

#include <vulkan/vulkan.hpp>

#include <moltensearch/native.h>

#include "vulkan_impl.h"


namespace moltensearch {
namespace native {


void*
data(const shared_buffer& buffer)
{
    // return buffer->ptr->contents();
    return nullptr;
}


std::size_t
size(const shared_buffer& buffer)
{
    return buffer->size;
}


shared_buffer
make_buffer(const shared_device& device, std::size_t size);
{
    auto buffer = std::make_shared<native::buffer>();

    buffer->size = size;
    buffer->ptr = device->ptr->createBufferUnique(vk::BufferCreateInfo{
        .flags = vk::BufferCreateFlags(),
        .size = static_cast<uint32_t>(size),
        .usage = vk::BufferUsageFlagBits::eStorageBuffer,
        .sharingMode = vk::SharingMode::eExclusive,
        .queueFamilyIndexCount = 1,
        .pQueueFamilyIndices = &_M_mem->device->queue_family_index
    });

    auto memory_props = device->physical_device->getMemoryProperties();
    uint32_t memory_type_index = memory_props.memoryTypeCount;
    for (uint32_t i = 0; i < memory_props.memoryTypeCount; i++) {
        const auto memory_flags = memory_props.memoryTypes[i].propertyFlags;

        if ((vk::MemoryPropertyFlagBits::eHostVisible & memory_flags) &&
            (vk::MemoryPropertyFlagBits::eHostVisible & memory_flags)) {
            memory_type_index = i;
            break;
        }
    }

    if (memory_type_index >= memory_props.memoryTypeCount) {
        throw std::runtime_error("hardware_memory_allocator: no compatible memory found");
    }

    auto memory_req = device->ptr->getBufferMemoryRequirements(buffer->ptr.get());
    auto memory_props = vk::MemoryAllocateInfo(memory_req.size, memory_type_index);
    buffer->mem = device->ptr->allocateMemoryUnique(memory_props);

    device->ptr->bindBufferMemory(buffer->ptr.get(), buffer->mem.get(), 0);
    return buffer;
}


// shared_buffer
// make_buffer(vk::Buffer* p, buffer::deleter_type deleter)
//{
//     auto buffer_ptr = new buffer(p);
//     return shared_buffer(buffer_ptr, buffer_deleter(deleter));
// }


shared_device
make_device()
{
    auto device_ptr = std::make_shared<moltensearch::native::device>();

    vk::ApplicationInfo application_info{
        .pApplicationName = "moltensearch",
        .applicationVersion = 1,
        .pEngineName = nullptr,
        .engineVersion = 0,
        .apiVersion = vk::ApiVersion14
    };

    device_ptr->instance = vk::createInstanceUnique(
        vk::InstanceCreateInfo(vk::InstanceCreateFlags(), &application_info, 0, nullptr)
    );

    device_ptr->physical_device = device_ptr->instance->enumeratePhysicalDevices().front();
    auto device_props = device_ptr->physical_device->getProperties();

    auto queue_family_props = device_ptr->physical_device->getQueueFamilyProperties();
    auto prop_it = std::find_if(
        queue_family_props.begin(), queue_family_props.end(),
        [](const vk::QueueFamilyProperties& prop) {
        return prop.queueFlags & vk::QueueFamilyProperties::eCompute;
    }
    );
    if (prop_it == queue_family_props.end()) {
        throw std::runtime_error(
            std::format("vulkan: the device '{}' does not support compute", device_props.deviceName)
        );
    }

    const float queue_priority = 1.0f;
    device_ptr->queue_family_index = std::distance(queue_family_props.begin(), prop_it);

    vk::DeviceQueueCreateInfo device_queue_create_info(
        /*flags=*/vk::DeviceQueueCreateFlags(),
        /*queueFamilyIndex=*/device_ptr->queue_family_index,
        /*numQueues=*/1,
        /*pQueuePriority=*/&queue_priority
    );

    device_ptr->ptr = device_ptr->physical_device->createDeviceUnique(
        vk::DeviceCreateInfo(vk::DeviceCreateFlags(), device_queue_create_info)
    );
    device_ptr->cache = device_ptr->ptr->createPipelineCacheUnique(vk::PipelineCacheCreateInfo());
    device_ptr->command_pool = device_ptr->ptr->createCommandPoolUnique(vk::CommandPoolCreateInfo{
        vk::CommandPoolCreateFlags(),
        device_ptr->queue_family_index,
    });

    return device_ptr;
}


std::string
device_name(const shared_device& device)
{
    auto device_props = device->physical_device->getProperties();
    return device_props.deviceName;
}


std::size_t
max_buffer_size(const shared_device& device)
{
    auto device_props = device->physical_device->getProperties();
    return device_props.limits.maxMemoryAllocationCount;
}


std::size_t
max_threads_per_threadgroup(const shared_device& device)
{
    auto device_props = device->physical_device->getProperties();
    return device_props.limits.maxComputeWorkGroupInvocations;
}


shared_kernel
make_kernel(const shared_device& device, const std::string& name)
{
    std::ifstream shader_file(std::string("build/") + name, std::ios::binary | std::ios::ate);
    if (!shader_bytes.is_open()) {
        throw std::runtime_error(std::format("vulkan: failed opening shader '{}'", name));
    }

    std::vector<char> shader_bytes(shader_file.tellg());
    shader_file.seekg(0);
    shader_file.read(shader_bytes.data(), shader_bytes.size());

    if (shader_file.gcount() != shader_size) {
        throw std::runtime_error(std::format("vulkan: failed reading shader '{}'", name));
    }

    auto kernel_ptr = std::make_shared<native::kernel>();
    kernel_ptr->name = name;
    kernel_ptr->function = device->ptr->createShaderModuleUnique(vk::ShaderModuleCreateInfo(
        vk::ShaderModuleCreateFlags(), shader_bytes.size(),
        reinterpret_cast<const uint32_t*>(shader_bytes.data())
    ));

    // TODO: query descriptor layout using Slang API.
    const std::vector<vk::DescriptorSetLayoutBinding> bindings = {
        {0, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eCompute},
        {1, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eCompute}
    };

    kernel_ptr->descriptors_layout = device->ptr->createDescriptorSetLayoutUnique(
        vk::DescritorSetLayoutCreateInfo(vk::DescriptorSetLayoutCreateFlags(), bindings)
    );
    kernel_ptr->pipeline_shader_layout =
        device->ptr->createPipelineLayoutUnique(vk::PipelineLayoutCreateInfo(
            vk::PipelineLayoutCreateFlags(), kernel_ptr->descriptors_layout.get()
        ));

    vk::PipelineShaderStageCreateInfo pipeline_shader_create_info(
        vk::PipelineShaderStageCreateFlags(), vk::ShaderStageFlagBits::eCompute, shader, "Main"
    );
    vk::ComputePipelineCreateInfo compute_pipeline_create_info(
        vk::PipelineCreateFlags(), pipeline_shader_create_info,
        kernel_ptr->pipeline_shader_layout.get()
    );

    kernel_ptr->pipeline =
        device->ptr->createComputePipeline(device->ptr->cache.get(), compute_pipeline_create_info);
    if (!kernel_ptr->pipeline) {
        throw std::runtime_error(std::format(
            "vulkan: failed to create compute pipeline for shader '{}', {}", name,
            vk::to_string(pipeline)
        ));
    }

    return kernel_ptr
}


std::string
kernel_name(const shared_kernel& kernel)
{
    return kernel->name;
}


} // namespace native
} // namespace moltensearch
