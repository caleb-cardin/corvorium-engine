// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/FlagTypeMacro.hpp"

#include "EASTL/span.h"
#include "vma/vk_mem_alloc.h"

module Rendering:VulkanBuffer;
import :Types;
import Flags;

import vulkan;

namespace Corvorium::Rendering::Vulkan {

class VulkanCore;

class VulkanBuffer {
public:
    static ResultValue<VulkanBuffer> Create(const VulkanCore* Core, const BufferCreateParams& Params);
    static ResultValue<VulkanBuffer> CreateStaging(const VulkanCore* Core, u64 SizeBytes);

    VulkanBuffer() = default;
    VulkanBuffer(const VulkanBuffer& Other) = delete;
    VulkanBuffer& operator=(const VulkanBuffer& Other) = delete;

    VulkanBuffer(VulkanBuffer&& Other) noexcept = default;
    VulkanBuffer& operator=(VulkanBuffer&& Other) noexcept = default;

    ~VulkanBuffer();

    [[nodiscard]] vk::Buffer GetBuffer() const {return Buffer;}
    [[nodiscard]] void* GetMapped() const {return MappedMemory;}
    [[nodiscard]] vk::DeviceAddress GetDeviceAddress() const {CRVM_ASSERT(DeviceAddress != ~0u); return DeviceAddress;}

    void Flush(u64 InSize = 0, u64 Offset = 0) const;
    void Invalidate(u64 InSize = 0, u64 Offset = 0) const;

private:
    Auto<vk::Buffer> Buffer{nullptr};
    Auto<VmaAllocator> Allocator{nullptr};
    Auto<VmaAllocation> Allocation{nullptr};

    Auto<void*> MappedMemory{nullptr};
    vk::DeviceAddress DeviceAddress{~0u};

    vk::DeviceSize Size{};
};
}

