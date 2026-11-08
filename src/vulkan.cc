// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <algorithm>
#include <cstddef>
#include <format>
#include <fstream>

#include <spirv_reflect.h>
#include <vulkan/vulkan.hpp>
#include <zip.h>

#include <moltensearch/native.h>

#include "vulkan_impl.h"


namespace moltensearch {
namespace native {


struct zip_error {
    zip_error_t e;

    zip_error(const zip_error&) = delete;
    zip_error(zip_error&&) = default;

    explicit zip_error(int code) { zip_error_init_with_code(&e, code); }

    zip_error&
    operator=(const zip_error&) = delete;

    zip_error_t*
    get()
    {
        return &e;
    }

    const char*
    str()
    {
        return zip_error_strerror(&e);
    }

    ~zip_error() { zip_error_fini(&e); }
};


void
declare_mapped(const shared_buffer& b)
{
    if (b->mapped == nullptr && b->mem) {
        b->mapped = b->device->ptr->mapMemory(b->mem.get(), 0, b->size);
    }
}


void
undeclare_mapped(buffer* b)
{
    if (b->mapped != nullptr && b->mem) {
        // TODO: flush mapped memory for non-coherent memory systems.
        // b->device->flushMappedMemoryRanges(vk::MappedMemoryRange(b->mem.get(), 0, b->size));
        b->device->ptr->unmapMemory(b->mem.get());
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
make_buffer(const shared_device& device, std::size_t size, vk::BufferUsageFlags usage)
{
    auto buffer = std::shared_ptr<native::buffer>(new native::buffer(), buffer_deleter());
    auto buffer_info = vk::BufferCreateInfo{
        /*flags=*/vk::BufferCreateFlags(),
        /*size=*/static_cast<uint32_t>(size),
        /*usage=*/usage,
        /*sharingMode=*/vk::SharingMode::eExclusive,
        /*queueFamilyIndexCount=*/1,
        /*pQueueFamilyIndices=*/&device->queue_family_index
    };

    buffer->usage = usage;
    buffer->size = size;
    buffer->device = device;
    buffer->ptr = device->ptr->createBufferUnique(buffer_info);

    auto memory_request = device->ptr->getBufferMemoryRequirements(buffer->ptr.get());
    auto memory_types = device->physical_device.getMemoryProperties().memoryTypes;

    uint32_t memory_index;
    constexpr auto memory_want =
        (vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

    // The memory request has a support flag that needs to be asserted to ensure memory
    // support. Due to that, the search process should happen on every buffer allocation.
    for (memory_index = 0; memory_index < memory_types.size(); memory_index++) {
        const auto& memory_type = memory_types[memory_index];
        const auto supported = memory_request.memoryTypeBits & (1u << memory_index);
        const auto matching = (memory_type.propertyFlags & memory_want) == memory_want;
        if (supported && matching) {
            break;
        }
    }
    if (memory_index == memory_types.size()) {
        throw std::runtime_error("vulkan: no compatible memory found");
    }

    auto memory_info = vk::MemoryAllocateInfo(memory_request.size, memory_index);
    buffer->mem = device->ptr->allocateMemoryUnique(memory_info);

    device->ptr->bindBufferMemory(buffer->ptr.get(), buffer->mem.get(), 0);
    return buffer;
}


auto
make_kernel_lib(const std::filesystem::path& path)
{
    std::unordered_map<std::string, std::vector<char>> lib;

    using zip_ptr = std::unique_ptr<zip_t, decltype(&zip_discard)>;
    using zip_file_ptr = std::unique_ptr<zip_file_t, decltype(&zip_fclose)>;

    int errc = 0;
    zip_ptr za(zip_open(path.c_str(), ZIP_RDONLY, &errc), &zip_discard);
    if (za == nullptr) {
        zip_error err(errc);
        throw std::runtime_error(std::format("zip: failed opening spir-v library: {}", err.str()));
    }

    const zip_uint64_t size = zip_get_num_entries(za.get(), 0);
    for (zip_uint64_t i = 0; i < size; i++) {
        zip_stat_t st;
        if (zip_stat_index(za.get(), i, 0, &st) != 0) {
            continue;
        }
        if (!(st.valid & ZIP_STAT_NAME) || !(st.valid & ZIP_STAT_SIZE)) {
            continue;
        }

        const size_t name_len = std::strlen(st.name);
        if (name_len == 0 || st.name[name_len - 1] == '/') {
            continue;
        }

        zip_file_ptr zf(zip_fopen_index(za.get(), i, 0), &zip_fclose);
        if (zf == nullptr) {
            throw std::runtime_error(std::format(
                "zip: failed opening spir-v shader '{}', {}", st.name, zip_strerror(za.get())
            ));
        }

        std::vector<char> data(st.size);
        zip_uint64_t read = 0;
        while (read < st.size) {
            zip_int64_t r = zip_fread(zf.get(), data.data() + read, st.size - read);
            if (r <= 0) {
                throw std::runtime_error(std::format(
                    "zip: failed reading spir-v shader '{}', {}", st.name,
                    zip_file_strerror(zf.get())
                ));
            }
            read += static_cast<zip_uint64_t>(r);
        }

        lib.insert_or_assign(st.name, data);
    }

    return lib;
}


shared_device
make_device(const std::filesystem::path& path, std::size_t max_threads, std::size_t capacity)
{
    auto device_ptr = std::make_shared<moltensearch::native::device>();

    auto application_info = vk::ApplicationInfo(
        /*applicationName=*/"moltensearch",
        /*applicationVersion=*/1,
        /*engineName=*/nullptr,
        /*engineVersion=*/0,
        /*apiVersion=*/vk::ApiVersion14
    );

    auto instance_info = vk::InstanceCreateInfo(
        /*flags=*/vk::InstanceCreateFlags(),
        /*pApplicationInfo=*/&application_info,
        /*enabledLayerCount=*/0,
        /*enabledLayerNames=*/nullptr,
        /*enabledExtensionCount=*/0,
        /*EnabledExtensionNames=*/nullptr
    );
    device_ptr->instance = vk::createInstanceUnique(instance_info);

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

    // Allow to use N storage buffer descriptors per shader at max (those are going to be
    // used to encode shader parameters), and the same amount of uniform descriptors (those
    // are going to be used to encode layout of the tensors).
    auto shaders_dispatch_size = static_cast<uint32_t>((max_threads + 1) * capacity);
    auto buffers_dispatch_size = shaders_dispatch_size * 8;

    std::vector<vk::DescriptorPoolSize> buffers_dispatch_capacity(
        {{/*type=*/vk::DescriptorType::eStorageBuffer, /*descriptorCount=*/buffers_dispatch_size},
         {/*type=*/vk::DescriptorType::eUniformBuffer, /*descriptorCount=*/buffers_dispatch_size}}
    );

    // This configuration allows to schedule max_threads (in-flight frames), each
    // containing a
    device_ptr->storage_pool =
        device_ptr->ptr->createDescriptorPoolUnique(vk::DescriptorPoolCreateInfo(
            /*flags=*/vk::DescriptorPoolCreateFlags(),
            /*maxSets=*/buffers_dispatch_size,
            /*poolSizes=*/buffers_dispatch_capacity
        ));
    device_ptr->command_pool = device_ptr->ptr->createCommandPoolUnique(vk::CommandPoolCreateInfo{
        vk::CommandPoolCreateFlags(),
        device_ptr->queue_family_index,
    });
    device_ptr->lib = make_kernel_lib(path);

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
    return device_props.limits.maxStorageBufferRange;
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
    const auto it = device->lib.find(std::format("{}.spv", name));
    if (it == device->lib.end()) {
        throw std::runtime_error(std::format("vulkan: shader '{}' not found", name));
    }

    const auto& shader_bytes = it->second;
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

    kernel_ptr->threadgroup_layout =
        device->ptr->createDescriptorSetLayoutUnique(vk::DescriptorSetLayoutCreateInfo());

    std::vector<vk::DescriptorSetLayout> layouts(
        {kernel_ptr->threadgroup_layout.get(), kernel_ptr->descriptors_layout.get()}
    );
    kernel_ptr->pipeline_layout =
        device->ptr->createPipelineLayoutUnique(vk::PipelineLayoutCreateInfo(
            /*flags=*/vk::PipelineLayoutCreateFlags(),
            /*setLayoutCount=*/2,
            /*setLayouts=*/layouts.data()
        ));

    return kernel_ptr;
}


vk::SharedHandle<vk::Pipeline>
make_pipeline(
    const shared_device& device, const shared_kernel& kernel, const uint3& threadgroup_size
)
{
    if (auto it = kernel->pipelines.find(threadgroup_size); it != kernel->pipelines.end()) {
        return it->second;
    }

    const std::vector<vk::SpecializationMapEntry> numthreads{{
        {0, static_cast<uint32_t>(offsetof(uint3, x)), sizeof(uint32_t)},
        {1, static_cast<uint32_t>(offsetof(uint3, y)), sizeof(uint32_t)},
        {2, static_cast<uint32_t>(offsetof(uint3, z)), sizeof(uint32_t)},
    }};
    vk::SpecializationInfo spec_info(
        /*mapEntryCount=*/numthreads.size(),
        /*mapEntry=*/numthreads.data(),
        /*dataSize=*/sizeof(threadgroup_size),
        /*data=*/&threadgroup_size
    );

    vk::PipelineShaderStageCreateInfo pipeline_shader_create_info(
        /*flags=*/vk::PipelineShaderStageCreateFlags(),
        /*stage=*/vk::ShaderStageFlagBits::eCompute,
        /*module=*/kernel->function.get(),
        /*name=*/"Main",
        /*specializationInfo=*/&spec_info
    );
    vk::ComputePipelineCreateInfo compute_pipeline_create_info(
        /*flags=*/vk::PipelineCreateFlags(),
        /*stage=*/pipeline_shader_create_info,
        /*layout=*/kernel->pipeline_layout.get()
    );

    auto pipeline = device->ptr->createComputePipeline(
        /*piplineCache=*/device->cache.get(),
        /*createInfo=*/compute_pipeline_create_info
    );
    if (pipeline.result != vk::Result::eSuccess) {
        throw std::runtime_error(std::format(
            "vulkan: failed to create compute pipeline for shader '{}', {}", kernel->name,
            vk::to_string(pipeline.result)
        ));
    }

    vk::SharedHandle<vk::Pipeline> pipeline_ptr(pipeline.value, device->ptr);
    kernel->pipelines.insert_or_assign(threadgroup_size, pipeline_ptr);
    return pipeline_ptr;
}


std::string
kernel_name(const shared_kernel& kernel)
{
    return kernel->name;
}


} // namespace native
} // namespace moltensearch
