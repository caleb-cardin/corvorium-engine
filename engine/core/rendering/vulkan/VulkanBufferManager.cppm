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
    static Result<VulkanBufferManager> Create(VulkanCore* Core);

    ~VulkanBufferManager();

    VulkanBufferManager(const VulkanBufferManager&) = delete;
    VulkanBufferManager& operator=(const VulkanBufferManager&) = delete;

    VulkanBufferManager(VulkanBufferManager&&) noexcept = default;
    VulkanBufferManager& operator=(VulkanBufferManager&&) noexcept = default;

    [[nodiscard]] Result<BufferHandle> CreateBuffer(const BufferCreateParams& Params);
    void DestroyBuffer(BufferHandle Buffer, u32 CurrentFrame);

    [[nodiscard]] Result<VulkanBuffer*> FindBuffer(BufferHandle Buffer, u32 ForFrameIndex);
    [[nodiscard]] Result<const VulkanBuffer*> FindBuffer(BufferHandle Buffer, u32 ForFrameIndex) const;

    [[nodiscard]] Status WriteBufferRange(const BufferRange& Range, ConstByteView Data, BufferUploadMode Mode);
    [[nodiscard]] Result<DeviceAddress> GetBufferDeviceAddress(BufferHandle Buffer, u32 Frame);

    void NotifyFrameCompleted(u32 Frame);
private:
    struct DynamicBufferEntry {
        eastl::array<VulkanBuffer, kMaxFramesInFlight> Buffers{};
    };

    Auto<VulkanCore*> Core{nullptr};
    vk::CommandPool TransferCmdPool{nullptr};

    eastl::hash_map<BufferHandle, VulkanBuffer, HandleHash> GPUBuffers{};
    eastl::hash_map<BufferHandle, VulkanBuffer, HandleHash> HostVisBuffers{};
    eastl::hash_map<BufferHandle, DynamicBufferEntry, HandleHash> DynamicBuffers{};

    eastl::array<eastl::vector<VulkanBuffer>, kMaxFramesInFlight> BuffersToDestroy{};

    Status WriteBufferRangeImmediate(const BufferRange& Range, ConstByteView Data);
    Status WriteBufferRangeBatched(const BufferRange& Range, ConstByteView Data);
    Status WriteBufferRangeAsync(const BufferRange& Range, ConstByteView Data);

    VulkanBufferManager() = default;
};

}

