// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <algorithm>
#include <format>
#include <fstream>

#include <spirv_reflect.h>
#include <vulkan/vulkan.hpp>

#include <moltensearch/native.h>

#include "vulkan_impl.h"


namespace moltensearch {
namespace native {


void
declare_mapped(const shared_buffer& b)
{
    if (b->mapped == nullptr && b->mem) {
        b->mapped = b->device->mapMemory(b->mem.get(), 0, b->size);
    }
}


void
undeclare_mapped(buffer* b)
{
    if (b->mapped != nullptr && b->mem) {
        b->device->unmapMemory(b->mem.get());
        b->mapped = nullptr;
    }
}


void
undeclare_mapped(const shared_buffer& buffer)
{
    undeclare_mapped(buffer.get());
}


void*
data(const shared_buffer& b)
{
    if (b->mapped == nullptr) {
        throw std::invalid_argument("vulkan: the buffer is not memory-mapped");
    }
    return b->mapped;
}


std::size_t
size(const shared_buffer& buffer)
{
    return buffer->size;
}


shared_buffer
make_buffer(const shared_device& device, std::size_t size)
{
    auto buffer = std::shared_ptr<native::buffer>(new native::buffer(), buffer_deleter());
    auto buffer_info = vk::BufferCreateInfo()
                           .setFlags(vk::BufferCreateFlags())
                           .setSize(static_cast<uint32_t>(size))
                           .setUsage(vk::BufferUsageFlagBits::eStorageBuffer)
                           .setSharingMode(vk::SharingMode::eExclusive)
                           .setQueueFamilyIndexCount(1)
                           .setPQueueFamilyIndices(&device->queue_family_index);

    buffer->size = size;
    buffer->ptr = device->ptr->createBufferUnique(buffer_info);

    auto memory_props = device->physical_device.getMemoryProperties().memoryTypes;
    auto prop_it = std::find_if(memory_props.begin(), memory_props.end(), [](const auto& prop) {
        const auto memory_flags = prop.propertyFlags;
        return (
            (vk::MemoryPropertyFlagBits::eHostVisible & memory_flags) &&
            (vk::MemoryPropertyFlagBits::eHostVisible & memory_flags)
        );
    });
    if (prop_it == memory_props.end()) {
        throw std::runtime_error("hardware_memory_allocator: no compatible memory found");
    }

    auto memory_type_index = std::distance(memory_props.begin(), prop_it);
    auto memory_request = device->ptr->getBufferMemoryRequirements(buffer->ptr.get());
    auto memory_info = vk::MemoryAllocateInfo(memory_request.size, memory_type_index);
    buffer->mem = device->ptr->allocateMemoryUnique(memory_info);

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

    auto application_info = vk::ApplicationInfo()
                                .setPApplicationName("moltensearch")
                                .setApplicationVersion(1)
                                .setPEngineName(nullptr)
                                .setEngineVersion(0)
                                .setApiVersion(vk::ApiVersion14);

    auto instance_info =
        vk::InstanceCreateInfo(vk::InstanceCreateFlags(), &application_info, 0, nullptr);
    device_ptr->instance = vk::SharedHandle(vk::createInstance(instance_info));

    device_ptr->physical_device = device_ptr->instance->enumeratePhysicalDevices().front();
    auto physical_device_props = device_ptr->physical_device.getProperties();

    auto queue_family_props = device_ptr->physical_device.getQueueFamilyProperties();
    auto prop_it = std::find_if(
        queue_family_props.begin(), queue_family_props.end(),
        [](const vk::QueueFamilyProperties& prop) {
        return prop.queueFlags & vk::QueueFlagBits::eCompute;
    }
    );
    if (prop_it == queue_family_props.end()) {
        throw std::runtime_error(std::format(
            "vulkan: the device '{}' does not support compute", physical_device_props.deviceName
        ));
    }

    const float queue_priority = 1.0f;
    device_ptr->queue_family_index = std::distance(queue_family_props.begin(), prop_it);

    vk::DeviceQueueCreateInfo device_queue_create_info(
        /*flags=*/vk::DeviceQueueCreateFlags(),
        /*queueFamilyIndex=*/device_ptr->queue_family_index,
        /*numQueues=*/1,
        /*pQueuePriority=*/&queue_priority
    );

    auto device_props = vk::DeviceCreateInfo(vk::DeviceCreateFlags(), device_queue_create_info);
    device_ptr->ptr = vk::SharedHandle(device_ptr->physical_device.createDevice(device_props));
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
    auto device_props = device->physical_device.getProperties();
    return device_props.deviceName;
}


std::size_t
max_buffer_size(const shared_device& device)
{
    auto device_props = device->physical_device.getProperties();
    return device_props.limits.maxMemoryAllocationCount;
}


std::size_t
max_threads_per_threadgroup(const shared_device& device)
{
    auto device_props = device->physical_device.getProperties();
    return device_props.limits.maxComputeWorkGroupInvocations;
}


vulkan_ptr<vk::DescriptorSetLayout>
make_descriptors_layout(const shared_device& device, const uint32_t* code, std::size_t size)
{
    auto shader_module_deleter = [](SpvReflectShaderModule* p) {
        spvReflectDestroyShaderModule(p);
        delete p;
    };
    std::shared_ptr<SpvReflectShaderModule> shader_module(
        new SpvReflectShaderModule(), shader_module_deleter
    );

    auto result = spvReflectCreateShaderModule(size, code, shader_module.get());
    if (result != SPV_REFLECT_RESULT_SUCCESS) {
        throw std::runtime_error("spirv: failed creating shader module reflection");
    }

    uint32_t count = 0;
    result = spvReflectEnumerateDescriptorSets(shader_module.get(), &count, nullptr);
    if (result != SPV_REFLECT_RESULT_SUCCESS) {
        throw std::runtime_error("spirv: failed enumerating descriptor sets");
    }
    if (count != 1) {
        throw std::runtime_error(
            std::format("spirv: only a single descriptor set is supported, got {}", count)
        );
    }

    std::vector<SpvReflectDescriptorSet*> descriptor_sets(count);
    result = spvReflectEnumerateDescriptorSets(shader_module.get(), &count, descriptor_sets.data());
    if (result != SPV_REFLECT_RESULT_SUCCESS) {
        throw std::runtime_error("spirv: failed accessing descriptor set");
    }

    auto descriptor_set = descriptor_sets.front();
    std::vector<vk::DescriptorSetLayoutBinding> bindings(descriptor_set->binding_count);

    for (std::size_t i = 0; i < bindings.size(); i++) {
        const auto& binding_ref = *(descriptor_set->bindings[i]);
        auto& binding = bindings[i];

        uint32_t descriptor_count = 1;
        for (std::size_t dim = 0; dim < binding_ref.array.dims_count; dim++) {
            descriptor_count *= binding_ref.array.dims[dim];
        }

        binding.setBinding(binding_ref.binding);
        binding.setDescriptorType(static_cast<vk::DescriptorType>(binding_ref.descriptor_type));
        binding.setDescriptorCount(descriptor_count);
        binding.setStageFlags(static_cast<vk::ShaderStageFlagBits>(shader_module->shader_stage));
    }

    return device->ptr->createDescriptorSetLayoutUnique(vk::DescriptorSetLayoutCreateInfo(
        /*flags=*/vk::DescriptorSetLayoutCreateFlags(),
        /*bindings=*/bindings
    ));
}


shared_kernel
make_kernel(const shared_device& device, const std::string& name)
{
    std::ifstream shader_file(std::string("build/") + name, std::ios::binary | std::ios::ate);
    if (!shader_file.is_open()) {
        throw std::runtime_error(std::format("vulkan: failed opening shader '{}'", name));
    }

    std::vector<char> shader_bytes(shader_file.tellg());
    shader_file.seekg(0);
    shader_file.read(shader_bytes.data(), shader_bytes.size());

    if (shader_file.gcount() != shader_bytes.size()) {
        throw std::runtime_error(std::format("vulkan: failed reading shader '{}'", name));
    }

    auto shader_unicode = reinterpret_cast<const uint32_t*>(shader_bytes.data());

    auto kernel_ptr = std::make_shared<native::kernel>();
    kernel_ptr->name = name;
    kernel_ptr->function = device->ptr->createShaderModuleUnique(vk::ShaderModuleCreateInfo(
        /*flags=*/vk::ShaderModuleCreateFlags(),
        /*codeSize=*/shader_bytes.size(),
        /*pCode=*/shader_unicode
    ));

    // Reflect on SPIR-V shaders code and generate descriptor set layout for the
    // specified kernel. It's expected that shader has only a single descriptor set.
    kernel_ptr->descriptors_layout =
        make_descriptors_layout(device, shader_unicode, shader_bytes.size());

    kernel_ptr->pipeline_layout =
        device->ptr->createPipelineLayoutUnique(vk::PipelineLayoutCreateInfo(
            vk::PipelineLayoutCreateFlags(), kernel_ptr->descriptors_layout.get()
        ));

    vk::PipelineShaderStageCreateInfo pipeline_shader_create_info(
        vk::PipelineShaderStageCreateFlags(), vk::ShaderStageFlagBits::eCompute,
        kernel_ptr->function.get(), "Main"
    );
    vk::ComputePipelineCreateInfo compute_pipeline_create_info(
        vk::PipelineCreateFlags(), pipeline_shader_create_info, kernel_ptr->pipeline_layout.get()
    );

    auto pipeline =
        device->ptr->createComputePipelineUnique(device->cache.get(), compute_pipeline_create_info);
    if (pipeline.result != vk::Result::eSuccess) {
        throw std::runtime_error(std::format(
            "vulkan: failed to create compute pipeline for shader '{}', {}", name,
            vk::to_string(pipeline.result)
        ));
    }

    kernel_ptr->pipeline = std::move(pipeline.value);
    return kernel_ptr;
}


std::string
kernel_name(const shared_kernel& kernel)
{
    return kernel->name;
}


} // namespace native
} // namespace moltensearch
