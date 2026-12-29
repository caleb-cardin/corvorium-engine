// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "EASTL/optional.h"

#include "EASTL/optional.h"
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
    static Result<VulkanBuffer> Create(VulkanCore* Core, const BufferCreateParams& Params);
    static Result<VulkanBuffer> CreateStaging(VulkanCore* Core, u64 SizeBytes);

    VulkanBuffer() = default;
    VulkanBuffer(const VulkanBuffer& Other) = delete;
    VulkanBuffer& operator=(const VulkanBuffer& Other) = delete;

    VulkanBuffer(VulkanBuffer&& Other) noexcept = default;
    VulkanBuffer& operator=(VulkanBuffer&& Other) noexcept = default;

    ~VulkanBuffer();

    [[nodiscard]] vk::Buffer GetBuffer() const {return Buffer;}
    [[nodiscard]] void* GetMapped() const {return MappedMemory;}
    [[nodiscard]] vk::DeviceAddress GetDeviceAddress() const {return DeviceAddress;}
    [[nodiscard]] vk::DeviceSize GetSize() const {return Size;}

    /**
     * @return if IsResize == true, returns the old buffer;
     */
    Result<VulkanBuffer> Resize(u64 NewSize);

    void Flush(u64 InSize = 0, u64 Offset = 0) const;
    void Invalidate(u64 InSize = 0, u64 Offset = 0) const;

private:
    Auto<VulkanCore*> Core{nullptr};
    Auto<vk::Buffer> Buffer{nullptr};
    Auto<VmaAllocator> Allocator{nullptr};
    Auto<VmaAllocation> Allocation{nullptr};

    BufferUsage Usage{};
    BufferMemory Memory{};

    Auto<void*> MappedMemory{nullptr};
    vk::DeviceAddress DeviceAddress{~0u};

    vk::DeviceSize Size{};

    /**
     * @return if IsResize == true, returns the old buffer;
     */
    Result<eastl::optional<VulkanBuffer>> CreateOrResize_Internal(const BufferCreateParams& Params, bool IsResize);
};
}

