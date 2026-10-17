// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <algorithm>
#include <atomic>
#include <functional>
#include <iterator>
#include <list>
#include <queue>
#include <vector>

#include <moltensearch/kernel_thread.h>

#include "vulkan_impl.h"


namespace moltensearch {


template <typename It, typename T>
concept forward_iterator =
    std::forward_iterator<It> && std::same_as<typename std::iterator_traits<It>::value_type, T>;


struct kernel_queue {
    // These static attributes maintain the implementation of the asynchronous
    // callbacks execution. A separate thread keeps an infinite loop over the
    // backlog and calls the added callbacks in a FIFO order.
    //
    // Backlog size monotonically increases and launches only a single thread for
    // processing the registered callbacks.
    static std::queue<kernel_callback_type> backlog;
    static std::atomic<std::size_t> backlog_size;
    static std::atomic<std::size_t> thread_size;

    static std::mutex*
    get_backlog_mutex()
    {
        static std::mutex* mu = new std::mutex;
        return mu;
    }

    static std::queue<kernel_callback_type>*
    get_backlog()
    {
        static auto* q = new std::queue<kernel_callback_type>;
        return q;
    }

    /// Registers a completion handler that GPU devices calls immediately after the GPU
    /// finishes runnings commands in the command buffer.
    ///
    /// The method notifies a single thread that waits for processing new callbacks.
    static void
    on_completed(kernel_callback_type&& callback)
    {
        const std::scoped_lock lock(*get_backlog_mutex());
        auto& backlog = *get_backlog();
        backlog.push(std::move(callback));
        ++backlog_size;
        backlog_size.notify_one();
    }

    /// Take the first element from the backlog queue and execute callback.
    ///
    /// If the callback is waiting for a command queue completion through `waitForFences` call,
    /// then this method blocks, until the fence becomes ready.
    ///
    /// \return The number of callbacks left in the backlog.
    [[nodiscard]] static std::size_t
    dispatch_backlog_front()
    {
        kernel_callback_type cb = nullptr;
        std::size_t size = 0;
        {
            const std::scoped_lock lock(*get_backlog_mutex());
            auto& backlog = *get_backlog();
            if (!backlog.empty()) {
                cb = std::move(backlog.front());
                backlog.pop();
                size = backlog.size();
            }
        }
        if (cb) {
            cb();
        }
        return size;
    }

    /// Continuously processes the backlog until at least one thread is registered.
    ///
    /// It is expected that only a single thread is running this thread. Normally upon
    /// a \ref kernel_queue creation, a new thread is started to process a backlog of
    /// callbacks. But when there an active thread running, a new thread is not started.
    ///
    /// Also, once all \ref kernel_queue objects destroyed this loops stops.
    static void
    dispatch_backlog()
    {
        std::size_t old = 0;
        while (thread_size.load() > 0) {
            backlog_size.wait(old);
            old = backlog_size.load();
            while (dispatch_backlog_front() > 0) {
            }
        }
    }

    static void
    dispatch_backlog_thread()
    {
        if (thread_size.fetch_add(1) == 0) {
            std::thread(dispatch_backlog).detach();
        };
    }

    static void
    release_backlog_thread()
    {
        --thread_size;
    }

    // Keep the pointer to the Vulkan device, since it's used to create a command buffer
    // on the queue partitioning (when the kernel thread committed a complete batch).
    native::shared_device _M_device;
    vk::Queue _M_queue;
    native::vulkan_ptr<vk::CommandBuffer> _M_commands;

    // Signals should outlive the kernel queue instance, therefore we keep them as
    // shared pointers: semaphores connect adjacent queues, and fence synchronizes
    // access to the GPU-backed tensors with the host process.
    // native::vulkan_ptr<vk::Semaphore> prev_sem;
    // native::vulkan_ptr<vk::Semaphore> next_sem;
    native::vulkan_ptr<vk::Fence> _M_fence;

    // A list of descriptors that were created on scheduling of kernels, and which
    // should be freed from the pool, once the command buffer completes the execution.
    std::list<vk::DescriptorSet> _M_descriptors;
    native::shared_kernel _M_kernel;
    vk::SharedHandle<vk::Pipeline> _M_pipeline;

    /// The \ref kernel_queue constructor.
    ///
    /// The constructor creates an empty (1) command buffer, (2) a fence used to keep track
    /// of the command buffer completion, and (3) semaphore to ensure that command buffers
    /// are executed sequentially.
    kernel_queue(const native::shared_device& device_ptr)
    : _M_device(device_ptr),
      _M_queue(construct_command_queue(device_ptr)),
      _M_commands(construct_command_buffer(device_ptr)),
      // prev_sem(nullptr),
      // next_sem(device_ptr->ptr->createSemaphoreUnique(vk::SemaphoreCreateInfo())),
      _M_fence(device_ptr->ptr->createFenceUnique(vk::FenceCreateInfo())),
      _M_descriptors(),
      _M_kernel(),
      _M_pipeline()
    {
        kernel_queue::dispatch_backlog_thread();
    }

    /// The \ref kernel_queue move constructor.
    kernel_queue(kernel_queue&& other)
    : _M_device(other._M_device),
      _M_queue(other._M_queue),
      _M_commands(std::move(other._M_commands)),
      _M_fence(std::move(other._M_fence)),
      _M_kernel(std::move(other._M_kernel)),
      _M_pipeline(std::move(other._M_pipeline))
    {
        ++thread_size;
    }

    const native::shared_device&
    get_device() const
    {
        return _M_device;
    }

    static vk::Queue
    construct_command_queue(const native::shared_device& device)
    {
        return device->ptr->getQueue(device->queue_family_index, 0);
    }

    static native::vulkan_ptr<vk::CommandBuffer>
    construct_command_buffer(const native::shared_device& device)
    {
        auto command_buffers =
            device->ptr->allocateCommandBuffersUnique(vk::CommandBufferAllocateInfo(
                /*commandPool=*/device->command_pool.get(),
                /*level=*/vk::CommandBufferLevel::ePrimary,
                /*commandBufferCount=*/1
            ));

        auto commands = std::move(command_buffers.front());
        commands->begin(vk::CommandBufferBeginInfo(
            /*flags=*/vk::CommandBufferUsageFlagBits::eOneTimeSubmit
        ));
        return commands;
    }

    kernel_queue
    partition()
    {
        return kernel_queue(_M_device);
    }

    void
    enqueue(const native::shared_kernel& kernel, const dim3& threadgroup_size)
    {
        native::uint3 size(threadgroup_size.x, threadgroup_size.y, threadgroup_size.z);

        _M_kernel = kernel;
        _M_pipeline = native::make_pipeline(_M_device, kernel, size);
        _M_commands->bindPipeline(vk::PipelineBindPoint::eCompute, _M_pipeline.get());
    }

    template <forward_iterator<std::pair<native::shared_buffer, std::size_t>> ForwardIt>
    void
    enqueue(ForwardIt first, ForwardIt last)
    {
        if (!_M_kernel) {
            throw std::runtime_error("kernel_queue: unable to encode kernel parameters");
        }

        std::vector<vk::DescriptorSet> descriptor_sets;
        {
            std::scoped_lock lock(_M_device->storage_mu);
            vk::DescriptorSetAllocateInfo descriptor_alloc(
                /*descriptorPool=*/*_M_device->storage_pool,
                /*descriptorSetCount=*/1,
                /*pSetLayouts=*/&*_M_kernel->descriptors_layout
            );
            descriptor_sets = _M_device->ptr->allocateDescriptorSets(descriptor_alloc);
        }

        auto descriptor_set = descriptor_sets.front();
        _M_descriptors.push_back(descriptor_set);

        auto buffers_size = std::distance(first, last);
        std::vector<vk::WriteDescriptorSet> rwset(buffers_size);
        std::vector<vk::DescriptorBufferInfo> rwbufs(buffers_size);

        auto it = first;
        for (std::size_t i = 0; i < buffers_size && it != last; ++i) {
            const auto& [buffer, offset] = *it++;
            rwbufs[i] = vk::DescriptorBufferInfo(
                /*buffer=*/buffer->ptr.get(),
                /*offset=*/offset,
                /*range=*/native::size(buffer) - offset
            );

            vk::DescriptorType descriptor_type;
            if (buffer->usage == vk::BufferUsageFlagBits::eStorageBuffer) {
                descriptor_type = vk::DescriptorType::eStorageBuffer;
            } else if (buffer->usage == vk::BufferUsageFlagBits::eUniformBuffer) {
                descriptor_type = vk::DescriptorType::eUniformBuffer;
            } else {
                throw std::invalid_argument("kernel_queue: unsupported buffer usage type");
            }
            rwset[i] = vk::WriteDescriptorSet(
                /*dstSet=*/descriptor_set,
                /*dstBinding=*/i,
                /*dstArrayElement=*/0,
                /*descriptorCount=*/1,
                /*descriptorType=*/descriptor_type,
                /*pImageInfo=*/nullptr,
                /*pBufferInfo=*/&rwbufs.at(i)
            );
        }

        _M_device->ptr->updateDescriptorSets(rwset, {});

        // Bind the kernel parameters to the second descriptor set (index = 1), since
        // the first descriptor set (0) is reserved for setting up the threadgroup size
        // of the shader during the runtime.
        _M_commands->bindDescriptorSets(
            /*pipelineBindPoint=*/vk::PipelineBindPoint::eCompute,
            /*layout=*/_M_kernel->pipeline_layout.get(),
            /*firstSet=*/1,
            /*descriptorSets=*/{descriptor_set},
            /*dynamicOffsets=*/{}
        );
    }

    void
    dispatch(const dim3& threadgroups_per_grid)
    {
        _M_commands->dispatch(
            threadgroups_per_grid.x, threadgroups_per_grid.y, threadgroups_per_grid.z
        );
        _M_kernel = {};
        _M_pipeline = {};
    }

    static void
    wait_for_fence(
        native::vulkan_ptr<vk::Fence>&& fence,
        const native::shared_device& device,
        std::list<vk::DescriptorSet> descriptors
    )
    {
        auto _ = device->ptr->waitForFences(
            /*fenceCount=*/1, /*fences=*/&fence.get(), /*waitAll=*/VK_TRUE, /*timeout=*/UINT64_MAX
        );

        std::scoped_lock lock(device->storage_mu);
        for (auto& descriptor : descriptors) {
            auto _ = device->ptr->freeDescriptorSets(
                /*descriptorPool=*/device->storage_pool.get(),
                /*descriptorSetCount=*/1,
                /*descriptorSets=*/&descriptor
            );
        }
    }

    void
    commit()
    {
        // TODO: encode wait semaphore in the submission command.
        vk::SubmitInfo submit_info(
            /*waitSemaphoreCount=*/0,
            /*pWaitSemaphores=*/nullptr,
            /*pWaitDstStageMask=*/nullptr,
            /*commandBufferCount=*/1,
            /*pCommandBuffers=*/&_M_commands.get()
        );

        _M_commands->end();
        _M_queue.submit({submit_info}, _M_fence.get());

        // Put into the queue backlog a synchronization primitive, so that promise, that
        // is set in the kernel thread is released only when the device processed the
        // command buffer and updated the fence state.
        on_completed([fence = std::move(_M_fence), device = _M_device, sets = _M_descriptors](
                     ) mutable { kernel_queue::wait_for_fence(std::move(fence), device, sets); });
        _M_fence = {};
    }

    ~kernel_queue() { kernel_queue::release_backlog_thread(); }
};


std::atomic<std::size_t> kernel_queue::backlog_size = {0};
std::atomic<std::size_t> kernel_queue::thread_size = {0};


hardware_function_encoder::hardware_function_encoder(
    const std::shared_ptr<kernel_queue>& queue_ptr, hardware_function_encoder::allocator_type alloc
)
: _M_data_alloc(alloc),
  _M_layout_alloc(queue_ptr->get_device()),
  _M_queue(queue_ptr),
  _M_kernel(),
  _M_resources()
{}


void
hardware_function_encoder::initialize(const native::shared_kernel& kernel)
{
    _M_kernel = kernel;
}


void
hardware_function_encoder::encode(const void* data, std::size_t size)
{
    auto output_it = std::back_inserter(_M_resources.constants);
    std::copy_n(static_cast<const char*>(data), size, output_it);
}


void
hardware_function_encoder::encode(const native::shared_buffer& buffer, std::size_t offset)
{
    _M_resources.buffers.emplace_back(buffer, offset);
}


void
hardware_function_encoder::encode_memory_barrier(const native::shared_buffer& buffer)
{
    _M_resources.barriers.push_back(buffer);
}


void
hardware_function_encoder::on_completed(kernel_callback_type&& callback)
{
    _M_queue->on_completed(std::move(callback));
}


hardware_resources
hardware_function_encoder::dispatch(dim3 threads_per_grid, dim3 threadgroup_size)
{
    _M_queue->enqueue(_M_kernel, threadgroup_size);
    _M_queue->enqueue(_M_resources.buffers.begin(), _M_resources.buffers.end());
    _M_queue->dispatch(threads_per_grid / threadgroup_size);
    return _M_resources;
}


kernel_thread::kernel_thread(const native::shared_device& device, std::size_t cap)
: kernel_thread(std::make_shared<kernel_queue>(device), cap, hardware_memory_allocator(device))
{}


kernel_thread::kernel_thread(
    const std::shared_ptr<kernel_queue>& queue_ptr, std::size_t capacity, allocator_type alloc
)
: _M_allocator(alloc),
  _M_queue(queue_ptr),
  _M_promise(std::make_shared<promise_type>()),
  _M_future(_M_promise->get_future()),
  _M_callbacks(),
  _M_size(0),
  _M_capacity(capacity),
  _M_committed(false)
{}


void
kernel_thread::on_completed(kernel_callback_type&& callback)
{
    _M_callbacks.push(std::move(callback));
}


kernel_thread::~kernel_thread()
{
    // If thread was completed, the code below does absolutely nothing, otherwise,
    // on object deletion all commands are committed to the device.
    make_ready_at_thread_exit();
}


kernel_thread
kernel_thread::fork()
{
    auto queue_ptr = std::make_shared<kernel_queue>(_M_queue->partition());
    return kernel_thread(queue_ptr, _M_capacity, _M_allocator);
}


std::size_t
kernel_thread::size() const
{
    return _M_size;
}


void
kernel_thread::reserve(std::size_t capacity)
{
    _M_capacity = std::max(_M_capacity, capacity);
}


std::size_t
kernel_thread::capacity() const
{
    return _M_capacity;
}


bool
kernel_thread::joinable() const
{
    return (!_M_committed) && (_M_size < _M_capacity);
}


kernel_thread::allocator_type
kernel_thread::get_allocator() const
{
    return _M_allocator;
}


void
kernel_thread::set_allocator(const std::shared_ptr<allocator_type::outer_allocator_type>& alloc)
{
    _M_allocator = alloc;
}


void
kernel_thread::set_allocator(allocator_type alloc)
{
    _M_allocator = alloc;
}


void
kernel_thread::make_ready_at_thread_exit()
{
    if (!_M_committed && _M_queue) {
        // Enqueue all pending commands. This call also pushes the fence to be
        // awaited in a separate thread. After that we could add completion callbacks,
        // to ensure that pending cleanup happens only after commands completion.
        _M_queue->commit();

        // After the completion of the kernel execution, release the promise and
        // all blocked threads waiting for the completion of this kernel.
        _M_queue->on_completed([promise = _M_promise]() { promise->set_value(); });

        while (_M_callbacks.size() > 0) {
            _M_queue->on_completed(std::move(_M_callbacks.front()));
            _M_callbacks.pop();
        }
        _M_committed = true;
    }
}


recursive_kernel_thread::recursive_kernel_thread(
    const native::shared_device& device, std::size_t max_threads, std::size_t capacity
)
: _M_thread(std::make_shared<kernel_thread>(device, capacity)),
  _M_sema(std::make_shared<semaphore_type>(std::max(std::size_t(1), max_threads)))
{
    start_thread();
}


void
recursive_kernel_thread::start_thread()
{
    _M_sema->acquire();
    _M_thread->on_completed([sema = _M_sema]() { sema->release(); });
}


const std::shared_ptr<kernel_thread>&
recursive_kernel_thread::get_this_thread()
{
    if (!_M_thread->joinable()) {
        auto thread = std::make_shared<kernel_thread>(_M_thread->fork());
        _M_thread.swap(thread);

        start_thread();
    }
    return _M_thread;
}


} // namespace moltensearch
