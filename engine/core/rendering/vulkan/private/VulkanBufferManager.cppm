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
    switch (Params.Access)
    {
    case BufferType::GPU:
    {
        auto bufferRes = VulkanBuffer::Create(Core, Params);
        CRVM_LOG_RETURN_IF(!bufferRes.has_value(), ResultError(bufferRes.error()), VulkanLogger, kError, "Failed to create buffer");

        auto [it, success] = GPUBuffers.try_emplace(BufferHandle::New(), eastl::move(bufferRes.value()));
        CRVM_ASSERT(success);

        return it->first;
    }
    case BufferType::HostVisible:
    {
        auto bufferRes = VulkanBuffer::Create(Core, Params);
        CRVM_LOG_RETURN_IF(!bufferRes.has_value(), ResultError(bufferRes.error()), VulkanLogger, kError, "Failed to create buffer");

        auto [it, success] = HostVisBuffers.try_emplace(BufferHandle::New(), eastl::move(bufferRes.value()));
        CRVM_ASSERT(success);

        return it->first;
    }
    case BufferType::Dynamic:
    {
        DynamicBufferEntry entry{};

        for (auto& buffer : entry.Buffers)
        {
            auto bufferRes = VulkanBuffer::Create(Core, Params);
            CRVM_LOG_RETURN_IF(!bufferRes.has_value(), ResultError(bufferRes.error()), VulkanLogger, kError, "Failed to create buffer");
            buffer = eastl::move(bufferRes.value());
        }
        auto [it, success] = DynamicBuffers.try_emplace(BufferHandle::New(), eastl::move(entry));
        CRVM_ASSERT(success);

        return it->first;
    }
    case BufferType::Readback:
    {
        CRVM_LOG(VulkanLogger, kCritical, "Buffers with Readback access type are currently unsupported.");
        return ResultError(RenderResult::InternalError);
    }
    default:
    {
        CRVM_LOG(VulkanLogger, kCritical, "Unknown buffer access type");
        return ResultError(RenderResult::InternalError);
    }
    }
}

void VulkanBufferManager::DestroyBuffer(const BufferHandle Buffer, const u32 CurrentFrame)
{
    if (GPUBuffers.contains(Buffer))
    {
        const auto it = GPUBuffers.find(Buffer);
        BuffersToDestroy[CurrentFrame].emplace_back(eastl::move(it->second));
        GPUBuffers.erase(it);
    }
    else if (HostVisBuffers.contains(Buffer))
    {
        const auto it = HostVisBuffers.find(Buffer);
        BuffersToDestroy[CurrentFrame].emplace_back(eastl::move(it->second));
        HostVisBuffers.erase(it);
    }
    else if (DynamicBuffers.contains(Buffer))
    {
        const auto it = DynamicBuffers.find(Buffer);
        for (auto& buffer : it->second.Buffers)
        {
            BuffersToDestroy[CurrentFrame].emplace_back(eastl::move(buffer));
        }
        DynamicBuffers.erase(it);
    }
}

ResultValue<VulkanBuffer*> VulkanBufferManager::FindBuffer(const BufferHandle Buffer, const u32 ForFrameIndex)
{
    if (GPUBuffers.contains(Buffer))
    {
        const auto it = GPUBuffers.find(Buffer);
        return &it->second;
    }
    if (HostVisBuffers.contains(Buffer))
    {
        const auto it = HostVisBuffers.find(Buffer);
        return &it->second;
    }
    if (DynamicBuffers.contains(Buffer))
    {
        const auto it = DynamicBuffers.find(Buffer);
        return &it->second.Buffers[ForFrameIndex];
    }

    return ResultError(RenderResult::ResourceNotFound);
}

ResultValue<const VulkanBuffer*> VulkanBufferManager::FindBuffer(const BufferHandle Buffer, const u32 ForFrameIndex) const
{
    if (GPUBuffers.contains(Buffer))
    {
        const auto it = GPUBuffers.find(Buffer);
        return &it->second;
    }
    if (HostVisBuffers.contains(Buffer))
    {
        const auto it = HostVisBuffers.find(Buffer);
        return &it->second;
    }
    if (DynamicBuffers.contains(Buffer))
    {
        const auto it = DynamicBuffers.find(Buffer);
        return &it->second.Buffers[ForFrameIndex];
    }

    return ResultError(RenderResult::ResourceNotFound);
}

RenderResult VulkanBufferManager::WriteBufferRange(const BufferRange& Range, const ByteView Data, const BufferUploadMode Mode)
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

ResultValue<DeviceAddress> VulkanBufferManager::GetBufferDeviceAddress(const BufferHandle Buffer, [[maybe_unused]] const u32 Frame)
{
    VulkanBuffer* pBuffer{nullptr};
    if (GPUBuffers.contains(Buffer))
    {
        const auto it = GPUBuffers.find(Buffer);
        pBuffer = &it->second;
    }
    else if (HostVisBuffers.contains(Buffer))
    {
        const auto it = HostVisBuffers.find(Buffer);
        pBuffer = &it->second;
    }
    else if (DynamicBuffers.contains(Buffer))
    {
        const auto it = DynamicBuffers.find(Buffer);
        pBuffer = &it->second.Buffers[Frame];
    }
    else
    {
        return ResultError(RenderResult::NotSupported);
    }

    return pBuffer->GetDeviceAddress();
}

void VulkanBufferManager::NotifyFrameCompleted(const u32 Frame)
{
    BuffersToDestroy[Frame].clear();
}

RenderResult VulkanBufferManager::WriteBufferRangeImmediate(const BufferRange& Range, ByteView Data)
{
    CRVM_ASSERT(!Data.empty() && Data.size() <= Range.Size);
    CRVM_LOG_RETURN_IF(!GPUBuffers.contains(Range.Handle) && !DynamicBuffers.contains(Range.Handle),
                       RenderResult::ResourceNotFound,
                       VulkanLogger,
                       kError,
                       "Attempt to write to buffer that does not exist");

    if (GPUBuffers.contains(Range.Handle))
    {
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

        vk::Buffer dst = GPUBuffers.at(Range.Handle).GetBuffer();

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

        res = device.waitForFences(1, &fence, true, kMaxTimeout);
        CRVM_ASSERT(res == vk::Result::eSuccess);

        device.destroyFence(fence);
    }
    else if (HostVisBuffers.contains(Range.Handle))
    {
        auto it = GPUBuffers.find(Range.Handle);
        VulkanBuffer& buffer = it->second;
        auto* pMapped = static_cast<u8*>(buffer.GetMapped());

        std::memcpy(pMapped + Range.Offset, Data.data(), Range.Size);
        buffer.Flush(Range.Size, Range.Offset);
    }
    else if (DynamicBuffers.contains(Range.Handle))
    {
        auto it = DynamicBuffers.find(Range.Handle);
        VulkanBuffer& buffer = it->second.Buffers[Core->GetCurrentFrame()];
        auto* pMapped = static_cast<u8*>(buffer.GetMapped());

        std::memcpy(pMapped + Range.Offset, Data.data(), Range.Size);
        buffer.Flush(Range.Size, Range.Offset);
    }

    return RenderResult::Success;
}

RenderResult VulkanBufferManager::WriteBufferRangeBatched(const BufferRange& Range, ByteView Data) { return RenderResult::InternalError; }

RenderResult VulkanBufferManager::WriteBufferRangeAsync(const BufferRange& Range, ByteView Data) { return RenderResult::InternalError; }
}
