// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/array.h"
#include "EASTL/vector.h"
module Rendering:VulkanTransferScheduler;
import :VulkanBuffer;
import :Types;
import MemoryUtils;

import vulkan;

namespace Corvorium::Rendering::Vulkan {
class VulkanCore;
class VulkanBufferManager;
class VulkanBindlessManager;


class VulkanTransferScheduler {
    static constexpr u64 kDefaultStagingBlockSize = Mb(16);
    static constexpr u64 kDedicatedStagingThreshold = Mb(4);

public:
    static Result<VulkanTransferScheduler> Create(VulkanCore* Core);

    VulkanTransferScheduler() = default;
    ~VulkanTransferScheduler() = default;

    VulkanTransferScheduler(const VulkanTransferScheduler&) = delete;
    VulkanTransferScheduler& operator=(const VulkanTransferScheduler&) = delete;

    VulkanTransferScheduler(VulkanTransferScheduler&&) noexcept = default;
    VulkanTransferScheduler& operator=(VulkanTransferScheduler&&) noexcept = default;

    void Reset(u32 FrameIndex);
    [[nodiscard]] bool HasPending() const;

    /** @brief Records image transition/copy and buffer copy commands to UploadCmd.
     *
     * @note Transfer phases :
     * Image init layout -> Image to transfer dst -> Buffer resize -> Buffer upload -> Buffer copy -> Image upload -> Image to expected layout
     * @note Image uploads which have intersecting regions in the same batch is undefined.
     * @note If the image upload discards contents, it must be the first upload queued for that image. Otherwise, the discard is ignored.
     * @note Dependent copies in a single batch are undefined (A->B, B->C) TODO: Buffer copy dependency barriers
     *
     * @param CmdBuffer The command buffer to record transition/copy commands into. Assumes Begin()/End() are caller's responsibility.
     * @param FrameIndex The frame index which the record commands are intend for.
     */
    void Record(vk::CommandBuffer CmdBuffer, u32 FrameIndex);

    // GPU -> GPU

    [[nodiscard]] Status CopyBuffer(const BufferCopyDesc& Copy);
    void QueueBufferResize(vk::Buffer Src, BufferHandle Dst, u64 Size);

    // CPU -> GPU

    [[nodiscard]] Status UploadBuffer(const BufferUploadDesc& Upload);
    [[nodiscard]] Status UploadImage(const ImageUploadDesc& Upload);

    void InitImage(ImageHandle Image);

private:
    struct FrameStaging {
        eastl::vector<VulkanBuffer> General{};
        eastl::vector<VulkanBuffer> Dedicated{};
        u64 Offset{0}; // Current offset into General.back()
    };

    struct PendingBufferUpload {
        vk::Buffer SrcStaging{};
        u64 SrcOffset{};
        BufferHandle Dst{};
        u64 DstOffset{};
        u64 Size{};
    };

    struct PendingBufferResize {
        vk::Buffer Src{};
        BufferHandle Dst{};
        u64 Size{};
    };

    struct PendingImageUpload {
        vk::Buffer Src{};
        u64 SrcOffset{};
        u32 SrcRowLength{};
        ImageHandle Dst{};
        Rect3D Region{};
        bool DiscardContents{false};
    };

    VulkanCore* Core{nullptr};
    const VulkanBufferManager* BufferManager{nullptr};
    const VulkanBindlessManager* BindlessManager{nullptr};

    FrameStaging CurrentStaging{};
    eastl::array<FrameStaging, kMaxFramesInFlight> InFlightStaging{};
    eastl::vector<VulkanBuffer> FreeGeneralBlocks{};

    eastl::vector<ImageHandle> PendingImageInits{};
    eastl::vector<PendingImageUpload> PendingImageUploads{};

    eastl::vector<PendingBufferUpload> PendingBufferUploads{};
    eastl::vector<BufferCopyDesc> PendingBufferCopies{};
    eastl::vector<PendingBufferResize> PendingBufferResizes{};

    [[nodiscard]] VulkanBuffer* GetNextStagingBuffer(u64 Size, u64 Alignment, u64& Offset);
    [[nodiscard]] VulkanBuffer NewStagingBlock(u64 Size) const;

    void RecordImageInits(vk::CommandBuffer CmdBuffer);
    void RecordImageTransitionToTransfer(vk::CommandBuffer CmdBuffer);
    void RecordBufferTransfers(vk::CommandBuffer CmdBuffer);
    void RecordImageTransfers(vk::CommandBuffer CmdBuffer);
    void RecordImageTransitionFromTransfer(vk::CommandBuffer CmdBuffer);
};
}
