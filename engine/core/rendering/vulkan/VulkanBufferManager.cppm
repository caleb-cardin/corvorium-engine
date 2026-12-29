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
    [[nodiscard]] Status ResizeBuffer(BufferHandle Buffer, u64 NewSize, bool CopyContents);
    void DestroyBuffer(BufferHandle Buffer, u32 CurrentFrame);

    [[nodiscard]] VulkanBuffer* GetBuffer(BufferHandle Buffer);
    [[nodiscard]] const VulkanBuffer* GetBuffer(BufferHandle Buffer) const;

    [[nodiscard]] bool Contains(BufferHandle Buffer) const;

    [[nodiscard]] Status BufferWrite(BufferHandle Buffer, ConstByteView Data, u64 Offset);
    [[nodiscard]] Result<DeviceAddress> GetBufferDeviceAddress(BufferHandle Buffer);

    void NotifyFrameCompleted(u32 Frame);
    void ClearPending(u32 Frame);
private:

    Auto<VulkanCore*> Core{nullptr};
    vk::CommandPool TransferCmdPool{nullptr};

    eastl::hash_map<BufferHandle, VulkanBuffer, HandleHash> Buffers{};

    eastl::array<eastl::vector<VulkanBuffer>, kMaxFramesInFlight> BuffersToDestroy{};
    eastl::vector<VulkanBuffer> PendingResizeDeletions{};

    VulkanBufferManager() = default;
};

}

