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

VmaAllocationCreateFlags GetOptimalCreateFlags(vk::BufferUsageFlags Usage)
{
    VmaAllocationCreateFlags outFlags{0};
// TODO
    return outFlags;
}

VmaMemoryUsage GetOptimalUsage(const vk::BufferUsageFlags Usage)
{
    VmaMemoryUsage outUsage{VMA_MEMORY_USAGE_AUTO};
// TODO
    return outUsage;
}

ResultValue<VulkanBuffer> VulkanBuffer::Create(const BufferCreateParams& Params)
{
    CRVM_ASSERT(Params.Core);

    vk::BufferCreateInfo info{};
    info.size = Params.SizeBytes;
    info.usage = Params.Usage;
    info.sharingMode = Params.QueueFamilies.size() > 1 ? vk::SharingMode::eExclusive : vk::SharingMode::eConcurrent;
    info.pQueueFamilyIndices = Params.QueueFamilies.data();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.flags = GetOptimalCreateFlags(Params.Usage);
    allocCreateInfo.usage = GetOptimalUsage(Params.Usage);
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

    VulkanBuffer newBuffer{};
    newBuffer.Core = Params.Core;
    newBuffer.Buffer = buffer;
    newBuffer.Allocation = allocation;
    newBuffer.MappedMemory = allocationInfo.pMappedData ? allocationInfo.pMappedData : nullptr;
    newBuffer.AllocationOffset = allocationInfo.offset;
    newBuffer.Size = Params.SizeBytes;
    return newBuffer;
}

vk::Result VulkanBuffer::CopyFromMemory(const ByteView& Data, u64 Offset)
{
    const vk::DeviceSize memSize = Data.size_bytes();
    CRVM_LOG_RETURN_IF((Size - Offset) < memSize,
                       vk::Result::eErrorUnknown,
                       VulkanLogger,
                       kError,
                       "Attempted to fill image outside buffer bounds.");
    return vk::Result{vmaCopyMemoryToAllocation(Core->GetAllocator(), Data.data(), Allocation, AllocationOffset + Offset, memSize)};
}

vk::Result VulkanBuffer::CopyToMemory(ByteView& Data, u64 Offset)
{
    CRVM_LOG_RETURN_IF((Size - Offset) < Data.size_bytes(),
                       vk::Result::eErrorUnknown,
                       VulkanLogger,
                       kError,
                       "Attempted to read image outside buffer bounds.");
    return vk::Result{vmaCopyAllocationToMemory(Core->GetAllocator(), Allocation, AllocationOffset + Offset, (void*)Data.data(), Data.size_bytes())};
}
}
