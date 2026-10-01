// SPDX-License-Identifier: MPL-2.0
// SPDX-FileCopyrightText: 2025-2026 Yakau Bubnou
// SPDX-FileType: SOURCE

#include <atomic>
#include <functional>
#include <iterator>
#include <queue>
#include <vector>

#include <moltensearch/kernel_thread.h>

#include "vulkan_impl.h"


namespace moltensearch {


template <typename It, typename T>
concept forward_iterator =
    std::forward_iterator<It> && std::same_as<std::iterator_traits<It>::value_type, T>;


struct kernel_queue {
    // These static attributes maintain the implementation of the asynchronous
    // callbacks execution. A separate thread keeps an infinite loop over the
    // backlog and calls the added callbacks in a FIFO order.
    //
    // Backlog size monotonically increases and launches only a single thread for
    // processing the registered callbacks.
    static std::queue<kernel_callback_type> backlog;
    static std::once_flag backlog_once;
    static std::mutex backlog_mu;
    static std::atomic<std::size_t> backlog_size;

    static void
    on_completed(kernel_callback_type&& callback)
    {
        std::lock_guard<std::mutex> __lock(backlog_mu);
        backlog.push(std::move(callback));
        ++backlog_size;
        backlog_size.notify_one();
    }

    static void
    dispatch_backlog()
    {
        std::size_t old = 0;
        while (true) {
            backlog_size.wait(old);
            old = backlog_size.load();
            std::lock_guard __lock(backlog_mu);

            while (!backlog.empty()) {
                auto& cb = backlog.front();
                cb();
                backlog.pop();
            }
        }
    }

    static void
    dispatch_backlog_thread()
    {
        std::call_once(backlog_once, []() {
            std::thread t(dispatch_backlog);
            t.detach();
        });
    }

    // Keep the pointer to the Vulkan device, since it's used to create a command buffer
    // on the queue partitioning (when the kernel thread committed a complete batch).
    native::shared_device device;
    vk::Queue queue;
    vk::CommandBuffer commands;

    // Signals should outlive the kernel queue instance, therefore we keep them as
    // shared pointers: semaphores connect adjacent queues, and fence synchronizes
    // access to the GPU-backed tensors with the host process.
    vk::SharedHandle<vk::Semaphore> prev_sem;
    vk::SharedHandle<vk::Semaphore> next_sem;
    vk::SharedHandle<vk::Fence> fence;

    /// The \ref kernel_queue constructor.
    ///
    /// The constructor creates an empty (1) command buffer, (2) a fence used to keep track
    /// of the command buffer completion, and (3) semaphore to ensure that command buffers
    /// are executed sequentially.
    kernel_queue(const native::shared_device& device_ptr)
    : device(device_ptr),
      queue(make_command_queue(device_ptr)),
      commands(make_command_buffer(device_ptr)),
      prev_sem(nullptr),
      next_sem(device_ptr->ptr->createSemaphoreUnique(vk::SemaphoreCreateInfo())),
      fence(device_ptr->ptr->createFenceUnique(vk::FenceCreateInfo()))
    {
        kernel_queue::dispatch_backlog_thread();

        // Put into the queue backlog a synchronization primitive, so that promise, that
        // is set in the kernel thread only released, when the device processed the
        // command buffer and updated the fence state.
        on_completed([fence = fence, device = device]() {
            device->ptr->waitForFences({fence}, /*waitAll=*/true, /*timeout=*/uint64_t(-1));
        });
    }

    static vk::Queue
    make_command_queue(const native::shared_device& device)
    {
        return device->ptr->getQueue(device->queue_family_index, 0);
    }

    static vk::CommandBuffer
    make_command_buffer(const native::shared_device& device)
    {
        auto command_buffers = device->ptr->allocateCommandBuffers(vk::CommandBufferAllocateInfo(
            device->ptr->command_pool.get(), vk::CommandBufferLevel::ePrimary, 1
        ));

        auto commands = command_buffers.front();
        commands.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
        return commands;
    }

    kernel_queue
    partition()
    {
        return kernel_queue(device);
    }

    /// Registers a completion handler that GPU devices calls immediately after the GPU
    /// finishes runnings commands in the command buffer.
    void
    on_completed(kernel_callback_type callback)
    {
        kernel_queue::on_completed(std::move(callback));
    }

    /// \copydoc on_completed(kernel_callback_type)
    void
    on_completed(kernel_callback_type&& callback)
    {
        kernel_queue::on_completed(std::move(callback));
    }

    void
    begin(const native::shared_kernel& kernel)
    {
        commands.bindPipeline(vk::PipelineBindPoint::eCompute, kernel->pipeline.get());
    }

    template <forward_iterator<char> InputIt>
    commit(const native::shared_kernel& kernel, InputIt first, InputIt last)
    {
        commands.pushConstants(
            /*layout=*/kernel->pipeline_layout.get(),
            /*stageFlags=*/vk::ShaderStageFlagBits::eCompute,
            /*offset=*/0,
            /*size=*/std::distance(first, last),
            /*data=*/first
        );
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
            /*pCommandBuffers=*/&commands
        );

        commands->end();
        queue->submit({submit_info}, *fence);
    }
};


std::once_flag kernel_queue::backlog_once = {};
std::mutex kernel_queue::backlog_mu = {};
std::deque<kernel_callback_type> kernel_queue::backlog = {};
std::atomic<std::size_t> kernel_queue::backlog_size = {0};


hardware_function_encoder::hardware_function_encoder(
    const std::shared_ptr<kernel_queue>& queue_ptr, hardware_function_encoder::allocator_type alloc
)
: _M_allocator(alloc),
  _M_queue(queue_ptr),
  _M_kernel(),
  _M_buffer(0),
  _M_constants()
{}


void
hardware_function_encoder::initialize(const native::shared_kernel& kernel)
{
    _M_kernel = kernel;
}


void
hardware_function_encoder::encode(const void* data, std::size_t size)
{
    std::copy_n(static_cast<char*>(data), size, std::back_inserter(_M_constants));
}


void
hardware_function_encoder::encode(const native::shared_buffer& buffer, std::size_t offset)
{
    _M_queue->encoder->setBuffer(buffer->ptr, offset, _M_buffer++);
}


void
hardware_function_encoder::encode_memory_barrier(const native::shared_buffer& buffer)
{
    const MTL::Resource* resources[1] = {buffer->ptr};
    _M_queue->encoder->memoryBarrier(resources, 1);
}


void
hardware_function_encoder::on_completed(kernel_callback_type callback)
{
    _M_queue->on_completed(callback);
}


void
hardware_function_encoder::dispatch(dim3 grid, dim3 group)
{
    _M_queue->bind(kernel, _M_constants.begin(), _M_constants.end());
    _M_queue->dispatch(grid, group);
    _M_constants.clear();
}


kernel_thread::kernel_thread(
    const std::shared_ptr<kernel_queue>& queue_ptr, std::size_t capacity, allocator_type alloc
)
: _M_allocator(alloc),
  _M_queue(queue_ptr),
  _M_promise(std::make_shared<promise_type>()),
  _M_future(_M_promise->get_future()),
  _M_size(0),
  _M_capacity(capacity),
  _M_committed(false)
{
    // After the completion of the kernel execution, release the promise and
    // all blocked threads waiting for the completion of this kernel.
    _M_queue->on_completed([promise = _M_promise]() { promise->set_value(); });
}


void
kernel_thread::on_completed(kernel_callback_type callback)
{
    _M_queue->on_completed(callback);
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


void
kernel_thread::make_ready_at_thread_exit()
{
    if (!_M_committed) {
        _M_queue->commit();
        _M_committed = true;
    }
}


recursive_kernel_thread::recursive_kernel_thread(
    const native::shared_device& device, std::size_t thread_capacity
)
: _M_allocator(hardware_memory_allocator(device)),
  _M_thread(std::make_shared<kernel_thread>(
      std::make_shared<kernel_queue>(device), thread_capacity, _M_allocator
  )),
  _M_thread_capacity(thread_capacity)
{}


std::shared_ptr<kernel_thread>
recursive_kernel_thread::get_this_thread()
{
    if (!_M_thread->joinable()) {
        auto thread = std::make_shared<kernel_thread>(_M_thread->fork());
        _M_thread.swap(thread);
    }
    return _M_thread;
}


} // namespace moltensearch
