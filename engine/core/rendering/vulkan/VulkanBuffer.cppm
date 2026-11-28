// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/FlagTypeMacro.hpp"

#include "EASTL/span.h"
#include "vma/vk_mem_alloc.h"

module Rendering:VulkanBuffer;
import :Types;
import CommonTypes;
import Flags;

import vulkan;

namespace Corvorium::Rendering::Vulkan {

class VulkanCore;

enum class BufferAccess {
    Staging,
    Bindless
};

struct BufferCreateParams {
    VulkanCore* Core{nullptr};
    BufferAccess Access{};
    vk::BufferUsageFlags Usage{};
    vk::DeviceSize SizeBytes{};
    eastl::span<u32> QueueFamilies{};
    bool IsDedicated;
};

class VulkanBuffer {
public:
    static ResultValue<VulkanBuffer> Create(const BufferCreateParams& Params);

    VulkanBuffer(const VulkanBuffer& Other) = delete;
    VulkanBuffer& operator=(const VulkanBuffer& Other) = delete;

    VulkanBuffer(VulkanBuffer&& Other) noexcept = default;
    VulkanBuffer& operator=(VulkanBuffer&& Other) noexcept = default;

    ~VulkanBuffer();

    [[nodiscard]] vk::Buffer GetBuffer() const {return Buffer;}
    [[nodiscard]] void* GetMapped() const {return MappedMemory;}
    void Flush() const;
    [[nodiscard]] vk::DeviceAddress GetDeviceAddress() const {return DeviceAddress;}

private:
    Auto<VulkanCore*> Core{nullptr};
    Auto<vk::Buffer> Buffer{nullptr};
    Auto<VmaAllocation> Allocation{nullptr};

    Auto<void*> MappedMemory{nullptr};
    vk::DeviceAddress DeviceAddress{0};

    VkDeviceSize Offset{};
    VkDeviceSize Size{};

    VulkanBuffer() = default;
};
}

