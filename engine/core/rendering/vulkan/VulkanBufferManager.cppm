// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/array.h"
#include "EASTL/hash_map.h"
#include "EASTL/vector.h"

module Rendering:VulkanBufferManager;
import :Types;
import :VulkanUtils;
import :VulkanBuffer;

namespace Corvorium::Rendering::Vulkan {
class VulkanCore;

class VulkanBufferManager {
public:
    static ResultValue<VulkanBufferManager> Create(VulkanCore* Core);

    ~VulkanBufferManager();

    VulkanBufferManager(const VulkanBufferManager&) = delete;
    VulkanBufferManager& operator=(const VulkanBufferManager&) = delete;

    VulkanBufferManager(VulkanBufferManager&&) noexcept = default;
    VulkanBufferManager& operator=(VulkanBufferManager&&) noexcept = default;

    [[nodiscard]] ResultValue<BufferHandle> CreateBuffer(const BufferCreateParams& Params);
    void DestroyBuffer(BufferHandle Buffer, u32 CurrentFrame);

    [[nodiscard]] ResultValue<VulkanBuffer*> FindBuffer(BufferHandle Buffer);
    [[nodiscard]] ResultValue<const VulkanBuffer*> FindBuffer(BufferHandle Buffer) const;

    [[nodiscard]] ResultValue<VulkanBuffer*> FindDynamicBuffer(BufferHandle Buffer, u32 ForFrameIndex);
    [[nodiscard]] ResultValue<const VulkanBuffer*> FindDynamicBuffer(BufferHandle Buffer, u32 ForFrameIndex) const;

    [[nodiscard]] RenderResult WriteBufferRange(const BufferRange& Range, ByteView Data, BufferUploadMode Mode);

    void NotifyFrameCompleted(u32 Frame);
private:
    struct DynamicBufferEntry {
        eastl::array<VulkanBuffer, kMaxFramesInFlight> Buffers{};
    };

    Auto<VulkanCore*> Core{nullptr};
    vk::CommandPool TransferCmdPool{nullptr};

    eastl::hash_map<BufferHandle, VulkanBuffer, HandleHash> Buffers{};
    eastl::hash_map<BufferHandle, DynamicBufferEntry, HandleHash> DynamicBuffers{};

    eastl::array<eastl::vector<VulkanBuffer>, kMaxFramesInFlight> BuffersToDestroy{};

    RenderResult WriteBufferRangeImmediate(const BufferRange& Range, ByteView Data);
    RenderResult WriteBufferRangeBatched(const BufferRange& Range, ByteView Data);
    RenderResult WriteBufferRangeAsync(const BufferRange& Range, ByteView Data);

    VulkanBufferManager() = default;
};

}

