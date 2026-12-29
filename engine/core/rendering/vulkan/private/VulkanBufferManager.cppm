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
Result<VulkanBufferManager> VulkanBufferManager::Create(VulkanCore* Core)
{
    CRVM_ASSERT(Core);

    vk::CommandPoolCreateInfo poolInfo{};
    poolInfo.queueFamilyIndex = Core->GetQueueFamily(QueueRole::Transfer);

    vk::Device device = Core->GetDevice();

    auto poolRes = device.createCommandPool(poolInfo);
    CRVM_LOG_RETURN_IF(!poolRes.has_value(),
                       Fail(Error::InternalError),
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

Result<BufferHandle> VulkanBufferManager::CreateBuffer(const BufferCreateParams& Params)
{
    auto bufferRes = VulkanBuffer::Create(Core, Params);
    CRVM_LOG_RETURN_IF(!bufferRes, Fail(bufferRes.error()), VulkanLogger, kError, "Failed to create buffer");

    auto [it, success] = Buffers.try_emplace(BufferHandle::New(), eastl::move(bufferRes.value()));
    CRVM_ASSERT(success);

    return it->first;
}

Status VulkanBufferManager::ResizeBuffer(const BufferHandle Buffer, const u64 NewSize, const bool CopyContents)
{
    if (!Buffers.contains(Buffer)) return Fail(Error::ResourceNotFound);

    VulkanBuffer* newBuffer = &Buffers.find(Buffer)->second;
    if (newBuffer->GetSize() > NewSize) return {};

    auto oldBufferRes = newBuffer->Resize(NewSize);
    CRVM_LOG_RETURN_IF(!oldBufferRes, Fail(oldBufferRes.error()), VulkanLogger, kError, "Buffer resize failed");


    if (CopyContents)
    {
        auto* transferScheduler = Core->GetTransferScheduler();
        transferScheduler->QueueBufferResize(oldBufferRes.value().GetBuffer(), Buffer, oldBufferRes.value().GetSize());
    }

    PendingResizeDeletions.push_back(eastl::move(oldBufferRes.value()));

    return {};
}

void VulkanBufferManager::DestroyBuffer(const BufferHandle Buffer, const u32 CurrentFrame)
{
    if (Buffers.contains(Buffer))
    {
        const auto it = Buffers.find(Buffer);
        BuffersToDestroy[CurrentFrame].emplace_back(eastl::move(it->second));
        Buffers.erase(it);
    }
}

VulkanBuffer* VulkanBufferManager::GetBuffer(const BufferHandle Buffer)
{
    if (Buffers.contains(Buffer))
    {
        const auto it = Buffers.find(Buffer);
        return &it->second;
    }
    return nullptr;
}

const VulkanBuffer* VulkanBufferManager::GetBuffer(const BufferHandle Buffer) const
{
    if (Buffers.contains(Buffer))
    {
        const auto it = Buffers.find(Buffer);
        return &it->second;
    }
    return nullptr;
}

bool VulkanBufferManager::Contains(const BufferHandle Buffer) const
{
    return Buffers.contains(Buffer);
}

Status VulkanBufferManager::BufferWrite(const BufferHandle Buffer, const ConstByteView Data, const u64 Offset)
{
    if (!Buffers.contains(Buffer)) return Fail(Error::ResourceNotFound);

    const VulkanBuffer& buffer = Buffers.find(Buffer)->second;
    auto* pMapped = static_cast<u8*>(buffer.GetMapped());
    std::memcpy(pMapped + Offset, Data.data(), Data.size_bytes());
    buffer.Flush(Data.size_bytes(), Offset);
    return {};
}

Result<DeviceAddress> VulkanBufferManager::GetBufferDeviceAddress(const BufferHandle Buffer)
{
    if (!Buffers.contains(Buffer)) return Fail(Error::ResourceNotFound);
    return Buffers.find(Buffer)->second.GetDeviceAddress();
}

void VulkanBufferManager::NotifyFrameCompleted(const u32 Frame)
{
    BuffersToDestroy[Frame].clear();
}

void VulkanBufferManager::ClearPending(const u32 Frame)
{
    BuffersToDestroy[Frame].insert(BuffersToDestroy[Frame].end(),
        eastl::make_move_iterator(PendingResizeDeletions.begin()), eastl::make_move_iterator(PendingResizeDeletions.end()));
    PendingResizeDeletions.clear();
}
}
