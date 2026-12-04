// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/hash_map.h"
#include "EASTL/vector.h"

module Rendering:VulkanBufferManagerImpl;
import :VulkanBufferManager;
import :VulkanCore;
import :VulkanUtils;

namespace Corvorium::Rendering::Vulkan {

ResultValue<VulkanBufferManager> VulkanBufferManager::Create(VulkanCore* Core)
{
    CRVM_ASSERT(Core);

    vk::CommandPoolCreateInfo poolInfo{};
    poolInfo.queueFamilyIndex = Core->GetQueueFamily(QueueRole::Transfer);

    vk::Device device = Core->GetDevice();

    auto poolRes = device.createCommandPool(poolInfo);
    CRVM_LOG_RETURN_IF(!poolRes.has_value(),
                       ResultError(RenderResult::InternalError),
                       VulkanLogger,
                       kCritical,
                       "Failed to create dedicated transfer cmd pool");


    VulkanBufferManager manager{};
    manager.Core = Core;
    manager.TransferCmdPool = poolRes.value;
    return manager;
}

VulkanBufferManager::~VulkanBufferManager()
{
    if (Core)
    {
        vk::Device device = Core->GetDevice();
        device.destroyCommandPool(TransferCmdPool);
        TransferCmdPool = nullptr;
    }
}

ResultValue<BufferHandle> VulkanBufferManager::CreateBuffer(const BufferCreateParams& Params)
{
    CRVM_LOG_RETURN_IF(Params.Access != BufferType::GPU,
                       ResultError(RenderResult::InternalError),
                       VulkanLogger,
                       kCritical,
                       "Buffers with access type != GPU are currently unsupported.");
    auto bufferRes = VulkanBuffer::Create(Core, Params);
    CRVM_LOG_RETURN_IF(!bufferRes.has_value(), ResultError(bufferRes.error()), VulkanLogger, kError, "Failed create buffer");

    auto [it, success] = Buffers.try_emplace(BufferHandle::New(), eastl::move(bufferRes.value()));
    CRVM_ASSERT(success);

    return it->first;
}

void VulkanBufferManager::DestroyBuffer(BufferHandle Buffer, u32 CurrentFrame)
{
    if (!Buffers.contains(Buffer)) return;

    auto it = Buffers.find(Buffer);
    BuffersToDestroy[CurrentFrame].emplace_back(eastl::move(it->second));
    Buffers.erase(it);
}

RenderResult VulkanBufferManager::WriteBufferRange(const BufferRange& Range, ByteView Data, BufferUploadMode Mode)
{
    switch (Mode)
    {
    case BufferUploadMode::Immediate:
        return WriteBufferRangeImmediate(Range, Data);
    case BufferUploadMode::Batched:
        return WriteBufferRangeBatched(Range, Data);
    case BufferUploadMode::Async:
        return WriteBufferRangeAsync(Range, Data);
    default: CRVM_ASSERT_MSG(false, "Unhandled buffer upload mode");
        return RenderResult::InternalError;
    }
}

void VulkanBufferManager::NotifyFrameCompleted(u32 Frame)
{
    BuffersToDestroy[Frame].clear();
}

RenderResult VulkanBufferManager::WriteBufferRangeImmediate(const BufferRange& Range, ByteView Data)
{
    CRVM_ASSERT(Data.size() != 0 && Data.size() <= Range.Size);
    CRVM_LOG_RETURN_IF(!Buffers.contains(Range.Handle),
                       RenderResult::ResourceNotFound,
                       VulkanLogger,
                       kError,
                       "Attempt to write to buffer that does not exist");

    auto bufferRes = VulkanBuffer::CreateStaging(Core, Range.Size);
    CRVM_LOG_RETURN_IF(!bufferRes.has_value(), bufferRes.error(), VulkanLogger, kError, "Failed create staging buffer");
    VulkanBuffer stagingBuffer = eastl::move(bufferRes.value());

    const u64 copySize = eastl::min(Range.Size, Data.size());
    void* staging = stagingBuffer.GetMapped();
    CRVM_ASSERT(staging);
    std::memcpy(staging, Data.data(), copySize);
    stagingBuffer.Flush();

    vk::Device device = Core->GetDevice();

    vk::CommandBufferAllocateInfo allocInfo{};
    allocInfo.commandBufferCount = 1;
    allocInfo.commandPool = TransferCmdPool;

    vk::CommandBuffer cmd;
    vk::Result res = device.allocateCommandBuffers(&allocInfo, &cmd);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to allocate command pool");

    vk::Buffer dst = Buffers.at(Range.Handle).GetBuffer();

    vk::FenceCreateInfo fenceInfo{};
    auto fenceRes = device.createFence(fenceInfo);
    CRVM_ASSERT(fenceRes.has_value());
    vk::Fence fence = fenceRes.value;

    vk::CommandBufferBeginInfo begin{};
    res = cmd.begin(begin);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    vk::BufferCopy2 region{};
    region.size = copySize;
    region.srcOffset = 0;
    region.dstOffset = Range.Offset;

    vk::CopyBufferInfo2 copy{};
    copy.srcBuffer = stagingBuffer.GetBuffer();
    copy.dstBuffer = dst;
    copy.regionCount = 1;
    copy.pRegions = &region;

    cmd.copyBuffer2(copy);

    res = cmd.end();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    VulkanQueue* queue = Core->GetQueue(QueueRole::Transfer);

    vk::CommandBufferSubmitInfo cmdSubmit{};
    cmdSubmit.commandBuffer = cmd;

    vk::SubmitInfo2 submit{};
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &cmdSubmit;

    queue->Submit({&submit, 1}, fence);

    device.waitForFences(1, &fence, true, kMaxTimeout);
    device.destroyFence(fence);

    return RenderResult::Success;
}

RenderResult VulkanBufferManager::WriteBufferRangeBatched(const BufferRange& Range, ByteView Data) { return RenderResult::InternalError; }

RenderResult VulkanBufferManager::WriteBufferRangeAsync(const BufferRange& Range, ByteView Data) { return RenderResult::InternalError; }
}
