// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "vma/vk_mem_alloc.h"
module Rendering:VulkanBufferImpl;
import :VulkanBuffer;

import :VulkanCore;

import vulkan;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

namespace Corvorium::Rendering::Vulkan {

ResultValue<VulkanBuffer> VulkanBuffer::Create(const BufferCreateParams& Params)
{
    CRVM_ASSERT(Params.Core);

    // TODO: Buffer rework, this is all a bandaid

    vk::BufferCreateInfo info{};
    info.size = Params.SizeBytes;
    info.usage = Params.Usage;
    info.sharingMode = Params.QueueFamilies.size() == 1 ? vk::SharingMode::eExclusive : vk::SharingMode::eConcurrent;
    info.pQueueFamilyIndices = Params.QueueFamilies.data();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.flags = 0;
    allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
    if (Params.Access == BufferAccess::Staging)
    {
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    }
    else if (Params.Access == BufferAccess::Bindless)
    {
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    allocCreateInfo.requiredFlags = 0;
    allocCreateInfo.preferredFlags = 0;
    allocCreateInfo.memoryTypeBits = 0;
    allocCreateInfo.pool = nullptr;
    allocCreateInfo.pUserData = nullptr;
    allocCreateInfo.priority = 0.f;
    allocCreateInfo.minAlignment = 0;

    VmaAllocator allocator = Params.Core->GetAllocator();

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
                       ResultError(RenderError::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create Buffer.")

    vk::BufferDeviceAddressInfo addressInfo{};
    addressInfo.buffer = buffer;

    VulkanBuffer newBuffer{};
    newBuffer.Core = Params.Core;
    newBuffer.Buffer = buffer;
    newBuffer.Allocation = allocation;

    newBuffer.MappedMemory = allocationInfo.pMappedData ? allocationInfo.pMappedData : nullptr;
    if (Params.Usage & vk::BufferUsageFlagBits::eShaderDeviceAddress)
        newBuffer.DeviceAddress = Params.Core->GetDevice().getBufferAddress(&addressInfo);

    newBuffer.Offset = allocationInfo.offset;
    newBuffer.Size = Params.SizeBytes;
    return newBuffer;
}

VulkanBuffer::~VulkanBuffer()
{
    if (!Core) return;

    VmaAllocator allocator = Core->GetAllocator();
    vmaDestroyBuffer(allocator, Buffer.Native(), Allocation);

}

void VulkanBuffer::Flush() const
{
    vmaFlushAllocation(Core->GetAllocator(), Allocation, Offset, Size);
}
}
