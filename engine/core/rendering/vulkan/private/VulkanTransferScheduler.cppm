// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"


#include "EASTL/algorithm.h"
#include "EASTL/array.h"
#include "EASTL/set.h"
#include "EASTL/vector.h"
module Rendering:VulkanTransferSchedulerImpl;
import :VulkanTransferScheduler;
import :VulkanCore;
import :VulkanBindlessManager;
import :VulkanBufferManager;

namespace Corvorium::Rendering::Vulkan {
Result<VulkanTransferScheduler> VulkanTransferScheduler::Create(VulkanCore* Core)
{
    VulkanTransferScheduler uploader{};
    uploader.Core = Core;
    uploader.BindlessManager = Core->GetBindlessManager();
    uploader.BufferManager = Core->GetBufferManager();

    const vk::Device device = Core->GetDevice();

    vk::CommandPoolCreateInfo info{};
    info.queueFamilyIndex = Core->GetQueueFamily(QueueRole::Graphics);
    // TODO: VulkanUploader: between-frame uploads
#if 0
    for (auto& cmdPool: uploader.FrameCommandPools)
    {
        auto cmdPoolRes = device.createCommandPool(info);
        CRVM_LOG_RETURN_IF(!cmdPoolRes.has_value(),
                           Fail(Error::InternalError),
                           VulkanLogger,
                           kCritical,
                           "Failed to create uploader command pool(s)");
        cmdPool = cmdPoolRes.value;
    }
#endif
    for (u32 i = 0; i < kMaxFramesInFlight; ++i)
    {
        uploader.FreeGeneralBlocks.emplace_back(uploader.NewStagingBlock(kDefaultStagingBlockSize));
    }

    return uploader;
}

void VulkanTransferScheduler::Reset(const u32 FrameIndex)
{
    FrameStaging& done = InFlightStaging[FrameIndex];
    done.Dedicated.clear();
    if (!done.General.empty())
    {
        FreeGeneralBlocks.push_back(eastl::move(done.General.back()));
        done.General.pop_back();
    }
    done.General.clear();
    done.Offset = 0;
}

bool VulkanTransferScheduler::HasPending() const
{
    return !PendingBufferUploads.empty()
           || !PendingBufferResizes.empty()
           || !PendingBufferCopies.empty()
           || !PendingImageUploads.empty()
           || !PendingImageInits.empty();
}

void VulkanTransferScheduler::Record(const vk::CommandBuffer CmdBuffer, const u32 FrameIndex)
{
    RecordImageInits(CmdBuffer);

    static constexpr vk::MemoryBarrier2 kPostInitBarrier{
        vk::PipelineStageFlagBits2::eAllCommands,
        vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
        vk::PipelineStageFlagBits2::eCopy,
        vk::AccessFlagBits2::eTransferWrite | vk::AccessFlagBits2::eTransferRead,
    };
    static constexpr vk::DependencyInfo kPostInitDep{
        {},
        1,
        &kPostInitBarrier
    };
    CmdBuffer.pipelineBarrier2(kPostInitDep);

    RecordImageTransitionToTransfer(CmdBuffer);

    RecordBufferTransfers(CmdBuffer);

    RecordImageTransfers(CmdBuffer);

    static constexpr vk::MemoryBarrier2 kPostTransferBarrier{
        vk::PipelineStageFlagBits2::eCopy,
        vk::AccessFlagBits2::eTransferWrite,
        vk::PipelineStageFlagBits2::eAllCommands,
        vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
    };
    static constexpr vk::DependencyInfo kPostTransferDep{
        {},
        1,
        &kPostTransferBarrier
    };
    CmdBuffer.pipelineBarrier2(kPostTransferDep);

    RecordImageTransitionFromTransfer(CmdBuffer);

    eastl::swap(InFlightStaging[FrameIndex], CurrentStaging);
    PendingBufferUploads.clear();
    PendingBufferResizes.clear();
    PendingBufferCopies.clear();
    PendingImageUploads.clear();
    PendingImageInits.clear();
}

static bool IsRangeOverlapping(const u64 SrcOffset, const u64 DstOffset, const u64 Size)
{
    const u64 srcEnd = SrcOffset + Size;
    const u64 dstEnd = SrcOffset + Size;
    if (SrcOffset > DstOffset && SrcOffset < dstEnd) return true;
    if (srcEnd > DstOffset && srcEnd < dstEnd) return true;
    return false;
}

Status VulkanTransferScheduler::CopyBuffer(const BufferCopyDesc& Copy)
{
    if (Copy.Dst == Copy.Src && IsRangeOverlapping(Copy.SrcOffset, Copy.DstOffset, Copy.Size)) return Fail(Error::InvalidParameters);
    if (Copy.Size == 0) return Fail(Error::InvalidParameters);

    if (!BufferManager->Contains(Copy.Src) || !BufferManager->Contains(Copy.Dst)) return Fail(Error::ResourceNotFound);
    const u64 srcSize = BufferManager->GetBuffer(Copy.Src)->GetSize();
    if (Copy.SrcOffset + Copy.Size > srcSize) return Fail(Error::InvalidParameters);

    const u64 dstSize = BufferManager->GetBuffer(Copy.Dst)->GetSize();
    if (Copy.DstOffset + Copy.Size > dstSize) return Fail(Error::InvalidParameters);

    PendingBufferCopies.push_back(Copy);
    return {};
}

void VulkanTransferScheduler::QueueBufferResize(const vk::Buffer Src, const BufferHandle Dst, const u64 Size)
{
    if (!BufferManager->Contains(Dst)) return;
    for (auto& pending: PendingBufferResizes)
    {
        if (pending.Dst == Dst)
        {
            pending.Size = eastl::min(pending.Size, Size);
            return;
        }
    }
    PendingBufferResizes.push_back({Src, Dst, Size});
}

Status VulkanTransferScheduler::UploadBuffer(const BufferUploadDesc& Upload)
{
    if (!BufferManager->Contains(Upload.Buffer))return Fail(Error::ResourceNotFound);
    if (Upload.Data.empty())return Fail(Error::InvalidParameters);
    const vk::DeviceSize bufferSize = BufferManager->GetBuffer(Upload.Buffer)->GetSize();
    if (Upload.Offset + Upload.Data.size_bytes() > bufferSize) return Fail(Error::InvalidParameters);

    static constexpr u64 kDefaultBufferAlignment = 4;
    const u64 uploadSize = Upload.Data.size_bytes();
    u64 stagingOffset{};
    const VulkanBuffer* staging = GetNextStagingBuffer(uploadSize, kDefaultBufferAlignment, stagingOffset);

    auto* pMapped = static_cast<Byte*>(staging->GetMapped());
    std::memcpy(pMapped + stagingOffset, Upload.Data.data(), uploadSize);
    staging->Flush(uploadSize, stagingOffset);

    PendingBufferUpload& copy = PendingBufferUploads.emplace_back();
    copy.SrcStaging = staging->GetBuffer();
    copy.SrcOffset = stagingOffset;
    copy.Dst = Upload.Buffer;
    copy.DstOffset = Upload.Offset;
    copy.Size = uploadSize;

    return {};
}

Status VulkanTransferScheduler::UploadImage(const ImageUploadDesc& Upload)
{
    if (!BindlessManager->Contains(Upload.Image)) return Fail(Error::ResourceNotFound);
    if (BindlessManager->GetImage(Upload.Image)->GetLayout() == vk::ImageLayout::eUndefined) return Fail(Error::InvalidParameters);
    if (Upload.Data.empty()) return Fail(Error::InvalidParameters);
    vk::Extent3D extent = BindlessManager->GetImage(Upload.Image)->GetExtent();
    if (!Util::IsRectWithinExtent(extent, Util::ToVulkanOffset(Upload.Region.Offset), Util::ToVulkanExtent(Upload.Region.Size)))
        return Fail(Error::InvalidParameters);

    const u64 texelSize = Util::FormatTexelSize(Upload.DataFormat);
    if (texelSize == 0) return Fail(Error::InvalidParameters);

    const u64 width = Upload.Region.Size.X;
    const u64 height = Upload.Region.Size.Y;
    if (width == 0 || height == 0) return Fail(Error::InvalidParameters);

    const bool packed = Upload.ImageRowLength == 0;
    const u64 rowLength = packed ? width : Upload.ImageRowLength;
    const u64 skipX = packed ? 0 : Upload.Region.Offset.X;
    if (skipX + width > rowLength) return Fail(Error::InvalidParameters);

    const u64 reqBytes = (skipX + (height - 1) * rowLength + width) * texelSize;
    if (Upload.Data.size_bytes() < reqBytes) return Fail(Error::InvalidParameters);

    const u64 uploadSize = Upload.Data.size_bytes();
    u64 stagingOffset{};
    const VulkanBuffer* staging = GetNextStagingBuffer(uploadSize, texelSize, stagingOffset);

    auto* pMapped = static_cast<Byte*>(staging->GetMapped());
    std::memcpy(pMapped + stagingOffset, Upload.Data.data(), uploadSize);
    staging->Flush(uploadSize, stagingOffset);

    PendingImageUpload& copy = PendingImageUploads.emplace_back();
    copy.Src = staging->GetBuffer();
    copy.SrcOffset = stagingOffset + skipX * texelSize;
    copy.SrcRowLength = Upload.ImageRowLength;
    copy.Dst = Upload.Image;
    copy.Region = Upload.Region;
    copy.DiscardContents = Upload.DiscardContents;

    return {};
}

void VulkanTransferScheduler::InitImage(ImageHandle Image)
{
    PendingImageInits.emplace_back(Image);
}

VulkanBuffer* VulkanTransferScheduler::GetNextStagingBuffer(const u64 Size, const u64 Alignment, u64& Offset)
{
    if (Size > kDedicatedStagingThreshold)
    {
        return &CurrentStaging.Dedicated.emplace_back(NewStagingBlock(Size));
    }

    u64 aligned = Align(CurrentStaging.Offset, Alignment);
    if (CurrentStaging.General.empty() || aligned + Size > kDefaultStagingBlockSize)
    {
        if (!FreeGeneralBlocks.empty())
        {
            CurrentStaging.General.push_back(eastl::move(FreeGeneralBlocks.back()));
            FreeGeneralBlocks.pop_back();
        }
        else
        {
            CurrentStaging.General.emplace_back(NewStagingBlock(kDefaultStagingBlockSize));
        }
        aligned = 0;
    }
    Offset = aligned;
    CurrentStaging.Offset = aligned + Size;
    return &CurrentStaging.General.back();
}

VulkanBuffer VulkanTransferScheduler::NewStagingBlock(const u64 Size) const
{
    auto bufferRes = VulkanBuffer::CreateStaging(Core, Size);
    CRVM_ASSERT(bufferRes);
    return eastl::move(bufferRes.value());
}

void VulkanTransferScheduler::RecordImageInits(const vk::CommandBuffer CmdBuffer)
{
    static constexpr vk::ImageMemoryBarrier2 kBaseImgInit{
        vk::PipelineStageFlagBits2::eNone,
        vk::AccessFlagBits2::eNone,
        vk::PipelineStageFlagBits2::eAllCommands,
        vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eUndefined, // Overwritten
        vk::QueueFamilyIgnored,
        vk::QueueFamilyIgnored,
        nullptr, // overwritten
        vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}
    };
    if (PendingImageInits.empty()) return;
    eastl::vector<vk::ImageMemoryBarrier2> initBarriers{};
    initBarriers.reserve(PendingImageInits.size());
    CRVM_ASSERT(BindlessManager);
    for (auto& handle: PendingImageInits)
    {
        if (!BindlessManager->Contains(handle))
            continue;
        const VulkanImage* image = BindlessManager->GetImage(handle);

        auto& initBarrier = initBarriers.emplace_back(kBaseImgInit);

        initBarrier.newLayout = image->GetLayout();
        initBarrier.image = image->GetImage();
        initBarrier.subresourceRange.aspectMask = image->GetAspect();
    }
    vk::DependencyInfo initDeps{};
    initDeps.imageMemoryBarrierCount = static_cast<u32>(initBarriers.size());
    initDeps.pImageMemoryBarriers = initBarriers.data();

    CmdBuffer.pipelineBarrier2(initDeps);
}

void VulkanTransferScheduler::RecordImageTransitionToTransfer(const vk::CommandBuffer CmdBuffer)
{
    static constexpr vk::ImageMemoryBarrier2 kBaseImgToTransfer{
        vk::PipelineStageFlagBits2::eAllCommands,
        vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
        vk::PipelineStageFlagBits2::eCopy,
        vk::AccessFlagBits2::eTransferWrite,
        vk::ImageLayout::eUndefined, // Overwritten
        vk::ImageLayout::eUndefined, // Overwritten
        vk::QueueFamilyIgnored,
        vk::QueueFamilyIgnored,
        nullptr, // overwritten
        vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}
    };
    eastl::set<ImageHandle> imagesWithBarriers{};
    if (PendingImageUploads.empty()) return;

    CRVM_ASSERT(BindlessManager);
    eastl::vector<vk::ImageMemoryBarrier2> toTransferBarriers;
    toTransferBarriers.reserve(PendingImageUploads.size());
    for (const auto& pending: PendingImageUploads)
    {
        if (!BindlessManager->Contains(pending.Dst)) continue;
        if (imagesWithBarriers.contains(pending.Dst)) continue;
        const VulkanImage* image = BindlessManager->GetImage(pending.Dst);

        auto& toTransferBarrier = toTransferBarriers.emplace_back(kBaseImgToTransfer);

        toTransferBarrier.oldLayout = pending.DiscardContents ? vk::ImageLayout::eUndefined : image->GetLayout();
        toTransferBarrier.newLayout = vk::ImageLayout::eTransferDstOptimal;
        toTransferBarrier.image = image->GetImage();
        toTransferBarrier.subresourceRange.aspectMask = image->GetAspect();

        imagesWithBarriers.insert(pending.Dst);
    }
    vk::DependencyInfo toTransferDeps{};
    toTransferDeps.imageMemoryBarrierCount = static_cast<u32>(toTransferBarriers.size());
    toTransferDeps.pImageMemoryBarriers = toTransferBarriers.data();

    CmdBuffer.pipelineBarrier2(toTransferDeps);
    imagesWithBarriers.clear();
}

void VulkanTransferScheduler::RecordBufferTransfers(const vk::CommandBuffer CmdBuffer)
{
    auto CopyRegion = [&](const vk::Buffer Src, const u64 SrcOffset, const vk::Buffer Dst, const u64 DstOffset, const u64 Size) {
        vk::BufferCopy2 region{};
        region.srcOffset = SrcOffset;
        region.dstOffset = DstOffset;
        region.size = Size;
        vk::CopyBufferInfo2 copy{};
        copy.srcBuffer = Src;
        copy.dstBuffer = Dst;
        copy.regionCount = 1;
        copy.pRegions = &region;
        CmdBuffer.copyBuffer2(copy);
    };
    if (!PendingBufferResizes.empty())
    {
        for (const auto& pending: PendingBufferResizes)
        {
            if (!BufferManager->Contains(pending.Dst)) continue;
            const VulkanBuffer* dst = BufferManager->GetBuffer(pending.Dst);
            CopyRegion(pending.Src, 0, dst->GetBuffer(), 0, pending.Size);
        }
    }
    if (!PendingBufferUploads.empty())
    {
        CRVM_ASSERT(BufferManager);
        for (const auto& pending: PendingBufferUploads)
        {
            if (!BufferManager->Contains(pending.Dst)) continue;
            const VulkanBuffer* dst = BufferManager->GetBuffer(pending.Dst);
            CopyRegion(pending.SrcStaging, pending.SrcOffset, dst->GetBuffer(), pending.DstOffset, pending.Size);
        }
    }
    if (!PendingBufferCopies.empty())
    {
        CRVM_ASSERT(BufferManager);
        for (const auto& pending: PendingBufferCopies)
        {
            if (!BufferManager->Contains(pending.Dst) || !BufferManager->Contains(pending.Src)) continue;
            const VulkanBuffer* dst = BufferManager->GetBuffer(pending.Dst);
            const VulkanBuffer* src = BufferManager->GetBuffer(pending.Src);
            if (pending.SrcOffset + pending.Size > src->GetSize() || pending.DstOffset + pending.Size > dst->GetSize()) continue;
            CopyRegion(src->GetBuffer(), pending.SrcOffset, dst->GetBuffer(), pending.DstOffset, pending.Size);
        }
    }
}

void VulkanTransferScheduler::RecordImageTransfers(const vk::CommandBuffer CmdBuffer)
{
    if (PendingImageUploads.empty()) return;

    CRVM_ASSERT(BindlessManager);
    for (const auto& pending: PendingImageUploads)
    {
        if (!BindlessManager->Contains(pending.Dst))
            continue;
        const VulkanImage* image = BindlessManager->GetImage(pending.Dst);

        vk::BufferImageCopy region{};
        region.bufferOffset = pending.SrcOffset;
        region.bufferRowLength = pending.SrcRowLength;
        region.bufferImageHeight = 0;
        region.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
        region.imageOffset = Util::ToVulkanOffset(pending.Region.Offset);
        region.imageExtent = Util::ToVulkanExtent(pending.Region.Size);

        CmdBuffer.copyBufferToImage(pending.Src, image->GetImage(), vk::ImageLayout::eTransferDstOptimal, 1, &region);
    }
}

void VulkanTransferScheduler::RecordImageTransitionFromTransfer(const vk::CommandBuffer CmdBuffer)
{
    static constexpr vk::ImageMemoryBarrier2 kBaseFromTransfer{
        vk::PipelineStageFlagBits2::eCopy,
        vk::AccessFlagBits2::eTransferWrite,
        vk::PipelineStageFlagBits2::eAllCommands,
        vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
        vk::ImageLayout::eUndefined, // Overwritten
        vk::ImageLayout::eUndefined, // Overwritten
        vk::QueueFamilyIgnored,
        vk::QueueFamilyIgnored,
        nullptr, // overwritten
        vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}
    };
    eastl::set<ImageHandle> imagesWithBarriers{};
    if (PendingImageUploads.empty()) return;

    CRVM_ASSERT(BindlessManager);
    eastl::vector<vk::ImageMemoryBarrier2> fromTransferBarriers{};
    fromTransferBarriers.reserve(PendingImageUploads.size());

    for (const auto& pending: PendingImageUploads)
    {
        if (!BindlessManager->Contains(pending.Dst)) continue;
        if (imagesWithBarriers.contains(pending.Dst)) continue;
        const VulkanImage* image = BindlessManager->GetImage(pending.Dst);

        auto& fromTransferBarrier = fromTransferBarriers.emplace_back(kBaseFromTransfer);

        fromTransferBarrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
        fromTransferBarrier.newLayout = image->GetLayout();
        fromTransferBarrier.image = image->GetImage();
        fromTransferBarrier.subresourceRange.aspectMask = image->GetAspect();

        imagesWithBarriers.insert(pending.Dst);
    }
    vk::DependencyInfo fromTransferDeps{};
    fromTransferDeps.imageMemoryBarrierCount = static_cast<u32>(fromTransferBarriers.size());
    fromTransferDeps.pImageMemoryBarriers = fromTransferBarriers.data();

    CmdBuffer.pipelineBarrier2(fromTransferDeps);
}
}
