// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/optional.h"

#include "vma/vk_mem_alloc.h"
module Rendering:VulkanBufferImpl;
import :VulkanBuffer;
import :VulkanCore;

import vulkan;

namespace Corvorium::Rendering::Vulkan {
static vk::BufferUsageFlagBits ToVulkanType(const BufferUsage Usage)
{
    switch (Usage)
    {
    case BufferUsage::ShaderResource:
        return vk::BufferUsageFlagBits::eShaderDeviceAddress;
    case BufferUsage::Index:
        return vk::BufferUsageFlagBits::eIndexBuffer;
    case BufferUsage::Indirect:
        return vk::BufferUsageFlagBits::eIndirectBuffer;
    case BufferUsage::Staging:
        return {};
    default: CRVM_ASSERT_MSG(false, "Unhandled BufferUsage type");
        return {};
    }
}

Result<VulkanBuffer> VulkanBuffer::Create(VulkanCore* Core, const BufferCreateParams& Params)
{
    VulkanBuffer buffer{};
    buffer.Core = Core;
    auto resOpt = buffer.CreateOrResize_Internal(Params, false);
    if (!resOpt) return Fail(resOpt.error());
    CRVM_ASSERT(!resOpt.value().has_value());
    return buffer;
}

Result<VulkanBuffer> VulkanBuffer::CreateStaging(VulkanCore* Core, const u64 SizeBytes)
{
    VulkanBuffer buffer{};
    buffer.Core = Core;
    BufferCreateParams params{};
    params.Usage = BufferUsage::Staging;
    params.Memory = BufferMemory::Mapped;
    params.SizeBytes = SizeBytes;
    auto resOpt = buffer.CreateOrResize_Internal(params, false);
    if (!resOpt) return Fail(resOpt.error());
    CRVM_ASSERT(!resOpt.value().has_value());
    return buffer;
}

VulkanBuffer::~VulkanBuffer()
{
    if (Allocator) vmaDestroyBuffer(Allocator, Buffer.Native(), Allocation);
}

Result<VulkanBuffer> VulkanBuffer::Resize(const u64 NewSize)
{
    BufferCreateParams resizeParams{};
    resizeParams.Usage = Usage;
    resizeParams.Memory = Memory;
    resizeParams.SizeBytes = NewSize;

    auto resOpt = CreateOrResize_Internal(resizeParams, true);
    if (!resOpt) return Fail(resOpt.error());
    CRVM_ASSERT(resOpt.value().has_value());
    return eastl::move(resOpt.value().value());
}

void VulkanBuffer::Flush(u64 InSize, const u64 Offset) const
{
    if (InSize == 0) InSize = Size;
    const auto res = static_cast<vk::Result>(vmaFlushAllocation(Allocator, Allocation, Offset, InSize));
    CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kWarning, "Buffer flush failed");
}

void VulkanBuffer::Invalidate(u64 InSize, const u64 Offset) const
{
    if (InSize == 0) InSize = Size;
    const auto res = static_cast<vk::Result>(vmaInvalidateAllocation(Allocator, Allocation, Offset, InSize));
    CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kWarning, "Buffer invalidate failed");
}

Result<eastl::optional<VulkanBuffer>> VulkanBuffer::CreateOrResize_Internal(const BufferCreateParams& Params, bool IsResize)
{
    CRVM_ASSERT(Core);
    CRVM_ASSERT(Params.SizeBytes > 0);

    vk::BufferCreateInfo info{};
    info.size = Params.SizeBytes;
    info.usage = ToVulkanType(Params.Usage);
    info.usage |= vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eTransferSrc;

    info.sharingMode = vk::SharingMode::eConcurrent;
    // TODO : Blanket queue family for now, specific if needed later
    eastl::array<u32, 2> queueFamilies{};
    auto qfRes = Core->GetQueueFamily(QueueRoleFlagBits::Graphics | QueueRoleFlagBits::Present);
    CRVM_LOG_RETURN_IF(!qfRes, Fail(Error::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[0] = qfRes.value();
    qfRes = Core->GetQueueFamily(QueueRole::Transfer);
    CRVM_LOG_RETURN_IF(!qfRes, Fail(Error::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[1] = qfRes.value();
    info.queueFamilyIndexCount = static_cast<u32>(queueFamilies.size());
    info.pQueueFamilyIndices = queueFamilies.data();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.flags = 0;

    if (Params.Memory == BufferMemory::GPU)
    {
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    else if (Params.Memory == BufferMemory::Mapped)
    {
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    else if (Params.Memory == BufferMemory::Readback)
    {
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    }

    allocCreateInfo.requiredFlags = 0;
    allocCreateInfo.preferredFlags = 0;
    allocCreateInfo.memoryTypeBits = 0;
    allocCreateInfo.pool = nullptr;
    allocCreateInfo.pUserData = nullptr;
    allocCreateInfo.priority = 0.f;
    allocCreateInfo.minAlignment = 0;

    // Resizing can leave Params.DebugName == nullptr to persist the old name on resize.
    void* pDebugName = const_cast<char*>(Params.DebugName);
    if (IsResize && !pDebugName)
    {
        VmaAllocationInfo oldInfo{};
        vmaGetAllocationInfo(Allocator, Allocation, &oldInfo);
        pDebugName = oldInfo.pUserData;
    }
    if (pDebugName)
    {
        allocCreateInfo.flags |= VMA_ALLOCATION_CREATE_USER_DATA_COPY_STRING_BIT;
        allocCreateInfo.pUserData = pDebugName;
    }

    VmaAllocator allocator = Core->GetAllocator();

    VmaAllocationInfo allocationInfo;
    vk::Buffer buffer{};
    VmaAllocation allocation{};
    VkResult res = vmaCreateBuffer(allocator,
                                   reinterpret_cast<VkBufferCreateInfo*>(&info),
                                   &allocCreateInfo,
                                   reinterpret_cast<VkBuffer*>(&buffer),
                                   &allocation,
                                   &allocationInfo);
    CRVM_LOG_RETURN_IF(res != VK_SUCCESS,
                       Fail(Error::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create Buffer.")


    if (Core->GetConfig().DeviceExtensions.IsEnabled(vk::EXTDebugUtilsExtensionName) && pDebugName)
    {
        vk::DebugUtilsObjectNameInfoEXT nameInfo{};
        nameInfo.objectType = vk::ObjectType::eBuffer;
        nameInfo.objectHandle = *reinterpret_cast<u64*>(&buffer);
        nameInfo.pObjectName = static_cast<char const*>(pDebugName);
        const auto nameRes = Core->GetDevice().setDebugUtilsObjectNameEXT(nameInfo);
        CRVM_LOG_IF(nameRes != vk::Result::eSuccess, VulkanLogger, kWarning, "Failed to set buffer debug object name");
    }

    eastl::optional<VulkanBuffer> oldBuffer{};
    if (IsResize)
    {
        VulkanBuffer& old = oldBuffer.emplace();
        old.Buffer = eastl::exchange(Buffer, {});
        old.Allocator = eastl::exchange(Allocator, {});
        old.Allocation = eastl::exchange(Allocation, {});
        old.Usage = eastl::exchange(Usage, {});
        old.Memory = eastl::exchange(Memory, {});
        old.MappedMemory = eastl::exchange(MappedMemory, {});
        old.DeviceAddress = eastl::exchange(DeviceAddress, {});
        old.Size = eastl::exchange(Size, {});
    }

    Buffer = buffer;
    Allocator = allocator;
    Allocation = allocation;
    Usage = Params.Usage;
    Memory = Params.Memory;
    MappedMemory = allocationInfo.pMappedData ? allocationInfo.pMappedData : nullptr;
    if (Params.Usage == BufferUsage::ShaderResource)
    {
        vk::BufferDeviceAddressInfo addressInfo{};
        addressInfo.buffer = buffer;
        DeviceAddress = Core->GetDevice().getBufferAddress(&addressInfo);
    }
    Size = Params.SizeBytes;

    return oldBuffer.has_value() ? eastl::move(oldBuffer) : eastl::optional<VulkanBuffer>{};
}

}
