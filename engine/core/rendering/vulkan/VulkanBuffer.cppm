// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/span.h"
#include "vma/vk_mem_alloc.h"

module Rendering:VulkanBuffer;
import CommonTypes;
import :Types;

import vulkan;

namespace Corvorium::Rendering::Vulkan {

class VulkanCore;

struct BufferCreateParams {
    VulkanCore* Core{nullptr};
    vk::BufferUsageFlags Usage{};
    vk::DeviceSize SizeBytes{};
    eastl::span<u32> QueueFamilies{};
};

class VulkanBuffer {
public:

    static ResultValue<VulkanBuffer> Create(const BufferCreateParams& Params);

    VulkanBuffer(const VulkanBuffer& Other) = delete;
    VulkanBuffer& operator=(const VulkanBuffer& Other) = delete;

    VulkanBuffer(VulkanBuffer&& Other) noexcept = default;
    VulkanBuffer& operator=(VulkanBuffer&& Other) noexcept = default;

    [[nodiscard]] vk::Result CopyFromMemory(const ByteView& Data, u64 Offset = 0);
    [[nodiscard]] vk::Result CopyToMemory(ByteView& Data, u64 Offset = 0);

private:
    Auto<VulkanCore*> Core{nullptr};
    Auto<vk::Buffer> Buffer{nullptr};
    Auto<VmaAllocation> Allocation{nullptr};
    Auto<void*> MappedMemory{nullptr};
    VkDeviceSize AllocationOffset{};
    VkDeviceSize Size{};

    VulkanBuffer() = default;
};
}

