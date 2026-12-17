// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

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
    default: CRVM_ASSERT_MSG(false, "Unhandled BufferUsage type");
        return {};
    }
}

ResultValue<VulkanBuffer> VulkanBuffer::Create(const VulkanCore* Core, const BufferCreateParams& Params)
{
    CRVM_ASSERT(Core);
    CRVM_ASSERT(Params.SizeBytes > 0);

    vk::BufferCreateInfo info{};
    info.size = Params.SizeBytes;
    info.usage = ToVulkanType(Params.Usage);

    if (Params.Access == BufferType::GPU)
        info.usage |= vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eTransferSrc;
    else if (Params.Access == BufferType::Readback)
        info.usage |= vk::BufferUsageFlagBits::eTransferDst;

    info.sharingMode = vk::SharingMode::eConcurrent;
    // TODO : Blanket queue family for now, specific if needed later
    eastl::array<u32, 2> queueFamilies{};
    auto qfRes = Core->GetQueueFamily(QueueRoleFlagBits::Graphics | QueueRoleFlagBits::Present);
    CRVM_LOG_RETURN_IF(!qfRes.has_value(), ResultError(RenderResult::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[0] = qfRes.value();
    qfRes = Core->GetQueueFamily(QueueRole::Transfer);
    CRVM_LOG_RETURN_IF(!qfRes.has_value(), ResultError(RenderResult::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[1] = qfRes.value();
    info.queueFamilyIndexCount = static_cast<u32>(queueFamilies.size());
    info.pQueueFamilyIndices = queueFamilies.data();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.flags = 0;

    if (Params.Access == BufferType::GPU)
    {
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    else if (Params.Access == BufferType::Dynamic || Params.Access == BufferType::HostVisible)
    {
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    else if (Params.Access == BufferType::Readback)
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
                       ResultError(RenderResult::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create Buffer.")


    VulkanBuffer newBuffer{};
    newBuffer.Buffer = buffer;
    newBuffer.Allocator = allocator;
    newBuffer.Allocation = allocation;

    newBuffer.MappedMemory = allocationInfo.pMappedData ? allocationInfo.pMappedData : nullptr;
    if (Params.Usage == BufferUsage::ShaderResource)
    {
        vk::BufferDeviceAddressInfo addressInfo{};
        addressInfo.buffer = buffer;
        newBuffer.DeviceAddress = Core->GetDevice().getBufferAddress(&addressInfo);
    }

    newBuffer.Size = Params.SizeBytes;
    return newBuffer;
}

ResultValue<VulkanBuffer> VulkanBuffer::CreateStaging(const VulkanCore* Core, const u64 SizeBytes)
{
    CRVM_ASSERT(Core);

    vk::BufferCreateInfo info{};
    info.size = SizeBytes;
    info.usage = vk::BufferUsageFlagBits::eTransferSrc;
    info.sharingMode = vk::SharingMode::eConcurrent;
    // TODO : Blanket queue family for now, specific if needed later
    eastl::array<u32, 2> queueFamilies{};
    auto qfRes = Core->GetQueueFamily(QueueRoleFlagBits::Graphics | QueueRoleFlagBits::Present);
    CRVM_LOG_RETURN_IF(!qfRes.has_value(), ResultError(RenderResult::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[0] = qfRes.value();
    qfRes = Core->GetQueueFamily(QueueRole::Transfer);
    CRVM_LOG_RETURN_IF(!qfRes.has_value(), ResultError(RenderResult::InitializationFailed), VulkanLogger, kError, "Failed to create buffer");
    queueFamilies[1] = qfRes.value();
    info.queueFamilyIndexCount = static_cast<u32>(queueFamilies.size());
    info.pQueueFamilyIndices = queueFamilies.data();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    allocCreateInfo.requiredFlags = 0;
    allocCreateInfo.preferredFlags = 0;
    allocCreateInfo.memoryTypeBits = 0;
    allocCreateInfo.pool = nullptr;
    allocCreateInfo.pUserData = nullptr;
    allocCreateInfo.priority = 0.f;
    allocCreateInfo.minAlignment = 0;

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
                       ResultError(RenderResult::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create Buffer.")


    VulkanBuffer newBuffer{};
    newBuffer.Buffer = buffer;
    newBuffer.Allocator = allocator;
    newBuffer.Allocation = allocation;
    newBuffer.MappedMemory = allocationInfo.pMappedData;

    newBuffer.Size = SizeBytes;
    return newBuffer;
}

VulkanBuffer::~VulkanBuffer()
{
    if (Allocator) vmaDestroyBuffer(Allocator, Buffer.Native(), Allocation);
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
}
