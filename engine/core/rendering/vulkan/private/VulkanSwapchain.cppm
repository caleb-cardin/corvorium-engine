// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

module Rendering:VulkanSwapchainImpl;
import vulkan;
import :VulkanSwapchain;
import :VulkanCore;

namespace Corvorium::Rendering::Vulkan {
ResultValue<VulkanSwapchain> VulkanSwapchain::Create(const VulkanSwapchainCreateParams& Params)
{
    CRVM_ASSERT(Params.Core);
    CRVM_ASSERT(Params.Surface);

    VulkanSwapchain swapchain{};

    swapchain.Core = Params.Core;
    swapchain.Surface = Params.Surface;
    swapchain.SelectSurfaceFormats();

    vk::PhysicalDevice physicalDevice = Params.Core->GetPhysicalDevice();
    vk::ResultValue result = physicalDevice.getSurfaceSupportKHR(Params.PresentQueue, swapchain.Surface);
    if (!result.has_value() || !result.value)
    {
        CRVM_LOG(VulkanLogger, kError, "Swapchain present not supported for provided queue family.");
        Params.Instance.destroySurfaceKHR(swapchain.Surface);
        return ResultError(RenderResult::InitializationFailed);
    }

    if (auto res = swapchain.CreateOrRecreateSwapchain(); res != RenderResult::Success)
    {
        CRVM_LOG(VulkanLogger, kError, "Failed to create swapchain.");
        swapchain.Teardown();
        return ResultError(res);
    }

    if (!swapchain.CreateSyncPrimitives())
    {
        CRVM_LOG(VulkanLogger, kError, "Failed to create swapchain sync primitives.");
        swapchain.Teardown();
        return ResultError(RenderResult::InitializationFailed);
    }

    return swapchain;
}

VulkanSwapchain::~VulkanSwapchain()
{
    Teardown();
}


void VulkanSwapchain::Teardown()
{
    if (!Core) return;

    if (vk::Device device = Core->GetDevice())
    {
        ReleaseCommandResources();

        for (auto view: FramebufferImageViews) device.destroyImageView(view);
        FramebufferImageViews.clear();
        FramebufferImages.clear();

        for (auto& pColor: ColorImages)
        {
            pColor.reset();
        }
        for (auto& pDepth: DepthImages)
        {
            pDepth.reset();
        }

        if (Swapchain)
        {
            device.destroySwapchainKHR(Swapchain);
            Swapchain = nullptr;
        }

        for (auto& sem: ImageAvailableSemaphores)
        {
            if (sem)
            {
                device.destroySemaphore(sem);
                sem = nullptr;
            }
        }

        for (auto& sem: FrameCompleteSemaphores)
        {
            if (sem) device.destroySemaphore(sem);
        }
        FrameCompleteSemaphores.clear();
    }

    if (Surface)
    {
        if (vk::Instance instance = Core->GetInstance())
        {
            instance.destroySurfaceKHR(Surface);
        }
        Surface = nullptr;
    }

    Initialized = false;
}

RenderResult VulkanSwapchain::CreateOrRecreateSwapchain()
{
    // TEMPORARY FIX TODO: Correctly handle swapchain resizing to avoid images destroy-during-use.
    vk::Device device = Core->GetDevice();
    vk::Result res = device.waitIdle();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    ReleaseCommandResources();

    Initialized = false;

    vk::SwapchainKHR oldSwapchain = nullptr;
    if (Swapchain)
    {
        oldSwapchain = Swapchain;
        FramebufferImages.clear();
        for (auto view: FramebufferImageViews)
        {
            device.destroyImageView(view);
        }
        FramebufferImageViews.clear();

        for (auto& pDepthImage: DepthImages)
        {
            pDepthImage.reset();
        }
    }

    // Surface query

    vk::PhysicalDeviceSurfaceInfo2KHR surfaceInfo2;
    surfaceInfo2.surface = Surface;
    vk::SurfaceCapabilities2KHR surfaceCaps;
    res = Core->GetPhysicalDevice().getSurfaceCapabilities2KHR(&surfaceInfo2, &surfaceCaps);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to get surface capabilities.");

    vk::Extent2D extent = surfaceCaps.surfaceCapabilities.currentExtent;
    if (extent.width == 0 || extent.height == 0)
    {
        return RenderResult::WindowMinimized;
    }

    // Swapchain creation
    auto queueFamilyRes = Core->GetQueueFamily(QueueRoleFlagBits::Graphics | QueueRoleFlagBits::Present);
    if (!queueFamilyRes.has_value()) return RenderResult::InitializationFailed;

    vk::SwapchainCreateInfoKHR info;
    info.surface = Surface;
    info.minImageCount = surfaceCaps.surfaceCapabilities.maxImageCount
                             ? std::min(surfaceCaps.surfaceCapabilities.minImageCount + 1, surfaceCaps.surfaceCapabilities.maxImageCount)
                             : surfaceCaps.surfaceCapabilities.minImageCount + 1;
    info.imageFormat = FormatMode.ColorFormat.format;
    info.imageColorSpace = FormatMode.ColorFormat.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferDst;
    info.imageSharingMode = vk::SharingMode::eExclusive;
    info.queueFamilyIndexCount = 1;
    info.pQueueFamilyIndices = &queueFamilyRes.value();
    info.preTransform = surfaceCaps.surfaceCapabilities.currentTransform;
    info.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
    info.presentMode = FormatMode.PresentMode;
    info.clipped = true;
    info.oldSwapchain = oldSwapchain;

    const vk::ResultValue scResult = device.createSwapchainKHR(info);
    CRVM_LOG_RETURN_IF(!scResult.has_value(), RenderResult::InitializationFailed, VulkanLogger, kError, "Failed to create swapchain.");
    Swapchain = scResult.value;
    CurrentExtent = extent;

    if (oldSwapchain)
    {
        device.destroySwapchainKHR(oldSwapchain);
    }

    // Swapchain Color attachments

    u32 imageCount;
    res = device.getSwapchainImagesKHR(Swapchain, &imageCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to get swapchain images.");
    FramebufferImages.resize(imageCount);
    res = device.getSwapchainImagesKHR(Swapchain, &imageCount, FramebufferImages.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to get swapchain images.");

    FramebufferImageViews.resize(imageCount);
    for (u32 i = 0; const auto& image: FramebufferImages)
    {
        vk::ImageViewCreateInfo viewInfo;
        viewInfo.image = image;
        viewInfo.viewType = vk::ImageViewType::e2D;
        viewInfo.format = FormatMode.ColorFormat.format;
        viewInfo.components = vk::ComponentMapping{};
        viewInfo.subresourceRange = vk::ImageSubresourceRange{vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};
        auto viewResult = device.createImageView(viewInfo);
        CRVM_LOG_RETURN_IF(!viewResult.has_value(),
                           RenderResult::InitializationFailed,
                           VulkanLogger,
                           kError,
                           "Failed to create swapchain image views.");
        FramebufferImageViews[i] = viewResult.value;
        ++i;
    }

    // Color render targets
    ImageCreateParams params;
    params.Core = Core;
    params.Extent = vk::Extent3D{extent.width, extent.height, 1};
    params.Format = Core->GetConfig().RenderTargetFormats.Color;
    params.QueueFamilies = eastl::span<u32>(&queueFamilyRes.value(), 1);
    params.Usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst;

    for (auto& pColorImage: ColorImages)
    {
        ResultValue<VulkanImage> colorResult = VulkanImage::Create(params);
        CRVM_LOG_RETURN_IF(!colorResult.has_value(),
                           RenderResult::InitializationFailed,
                           VulkanLogger,
                           kCritical,
                           "Failed to create depth attachment images.");
        pColorImage = eastl::make_unique<VulkanImage>(eastl::move(colorResult.value()));
    }


    // Swapchain depth stencil attachments
    params.Format = Core->GetConfig().RenderTargetFormats.DepthStencil;
    params.Usage = vk::ImageUsageFlagBits::eDepthStencilAttachment;

    for (auto& pDepthImage: DepthImages)
    {
        ResultValue<VulkanImage> depthResult = VulkanImage::Create(params);
        CRVM_LOG_RETURN_IF(!depthResult.has_value(),
                           RenderResult::InitializationFailed,
                           VulkanLogger,
                           kCritical,
                           "Failed to create depth attachment images.");
        pDepthImage = eastl::make_unique<VulkanImage>(eastl::move(depthResult.value()));
    }

    bIsOutOfDate = false;

    return RenderResult::Success;
}

void VulkanSwapchain::OnWindowResized(u32 Width, u32 Height)
{
    bIsOutOfDate = true;
    if (Width == 0 || Height == 0)
        bIsMinimized = true;
    else
        bIsMinimized = false;
}

vk::Result VulkanSwapchain::AcquireImage(const u32 Frame)
{
    const vk::Device device = Core->GetDevice();
    const auto result = device.acquireNextImageKHR(Swapchain, kMaxTimeout, ImageAvailableSemaphores[Frame]);
    if (result.result == vk::Result::eSuboptimalKHR) bIsOutOfDate = true;
    CRVM_LOG_RETURN_IF(!result.has_value() && (result.result != vk::Result::eSuboptimalKHR),
                       result.result,
                       VulkanLogger,
                       kError,
                       "Failed to acquire swapchain image.");
    LastAcquiredImage = result.value;

    FreeCommandBuffers(Frame);

    return InitializeCommandList(Frame);
}

vk::Result VulkanSwapchain::AllocateCommandBuffer(const u32 Frame, i32 Priority, vk::CommandBuffer& OutCmdBuf)
{
    if (Priority == kOrderPriorityMax) Priority--;
    if (Priority == kOrderPriorityMin) Priority++;
    return AllocateCommandBuffer_Internal(Frame, Priority, OutCmdBuf);
}

VulkanSwapchainSubmitInfo VulkanSwapchain::CollectSubmitInfo(u32 Frame)
{
    FrameCommandLists[Frame].Sort();
    const eastl::vector<FrameCommandList::OrderedBuffer>& cmdListBuffers = FrameCommandLists[Frame].CommandBuffers;

    VulkanSwapchainSubmitInfo retInfo{};
    retInfo.CommandBuffersInfo.resize(cmdListBuffers.size());
    eastl::transform(cmdListBuffers.begin(),
                     cmdListBuffers.end(),
                     retInfo.CommandBuffersInfo.begin(),
                     [](const FrameCommandList::OrderedBuffer& In) {
                         return vk::CommandBufferSubmitInfo{In.Cb};
                     });

    retInfo.WaitSemaphoreInfo.semaphore = ImageAvailableSemaphores[Frame];
    retInfo.WaitSemaphoreInfo.stageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
    retInfo.WaitSemaphoreInfo.deviceIndex = 0;

    retInfo.SignalSemaphoreInfo.semaphore = FrameCompleteSemaphores[LastAcquiredImage];
    retInfo.SignalSemaphoreInfo.stageMask = vk::PipelineStageFlagBits2::eAllCommands;
    retInfo.SignalSemaphoreInfo.deviceIndex = 0;

    return retInfo;
}

void VulkanSwapchain::GetPresentInfo(vk::SwapchainKHR& OutSwapchain, vk::Semaphore& OutFrameCompleteSemaphore, u32& OutImageIndex) const
{
    OutSwapchain = Swapchain;
    OutFrameCompleteSemaphore = FrameCompleteSemaphores[LastAcquiredImage];
    OutImageIndex = LastAcquiredImage;
}

void VulkanSwapchain::HandlePresentResult(vk::Result Result)
{
    switch (Result)
    {
    case vk::Result::eSuboptimalKHR:
        [[fallthrough]];
    case vk::Result::eErrorOutOfDateKHR:
        bIsOutOfDate = true;
        break;
    case vk::Result::eSuccess:
        break;
    default:
        CRVM_ASSERT_MSG(false, "Unexpected presentation error");
    }
}

void VulkanSwapchain::FillRenderingInfo(vk::RenderingAttachmentInfo& ColorAttachment,
                                        vk::RenderingAttachmentInfo& DepthAttachment,
                                        vk::RenderingInfo& RenderInfo,
                                        const RenderBeginOp BeginOp) const
{
    ColorAttachment.imageView = ColorImages[Core->GetCurrentFrame()]->GetImageView();
    ColorAttachment.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
    // TODO : MSAA
    ColorAttachment.loadOp = BeginOp == RenderBeginOp::Clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
    ColorAttachment.storeOp = vk::AttachmentStoreOp::eStore;
    ColorAttachment.clearValue = vk::ClearColorValue{0.f, 0.f, 0.f, 1.f};

    DepthAttachment.imageView = DepthImages[Core->GetCurrentFrame()]->GetImageView();
    DepthAttachment.imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
    DepthAttachment.loadOp = BeginOp == RenderBeginOp::Clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
    DepthAttachment.storeOp = vk::AttachmentStoreOp::eStore;
    DepthAttachment.clearValue = vk::ClearDepthStencilValue{1.f, 0};

    RenderInfo.renderArea = vk::Rect2D{{0, 0}, CurrentExtent};
    RenderInfo.layerCount = 1;
    RenderInfo.colorAttachmentCount = 1;
    RenderInfo.pColorAttachments = &ColorAttachment;
    RenderInfo.pDepthAttachment = &DepthAttachment;
}

bool VulkanSwapchain::CreateSyncPrimitives()
{
    const vk::Device device = Core->GetDevice();

    const vk::SemaphoreCreateInfo semaphoreInfo{};
    for (auto& semaphore: ImageAvailableSemaphores)
    {
        auto result = device.createSemaphore(semaphoreInfo);
        if (!result.has_value()) return false;
        semaphore = result.value;
    }
    FrameCompleteSemaphores.resize(FramebufferImages.size());
    for (auto& semaphore: FrameCompleteSemaphores)
    {
        auto result = device.createSemaphore(semaphoreInfo);
        if (!result.has_value()) return false;
        semaphore = result.value;
    }
    return true;
}

void VulkanSwapchain::RecreateFrameCompleteSema(const u32 NewCount)
{
    const vk::Device device = Core->GetDevice();
    constexpr vk::SemaphoreCreateInfo semaphoreInfo{};

    if (const u32 oldCount = FrameCompleteSemaphores.size(); NewCount == oldCount) return;
    else if (NewCount > oldCount)
    {
        FrameCompleteSemaphores.resize(NewCount);
        for (u32 i = oldCount; i < NewCount; ++i)
        {
            auto result = device.createSemaphore(semaphoreInfo);
            if (!result.has_value()) return;
            FrameCompleteSemaphores[i] = result.value;
        }
    }
    else // NewCount < oldCount
    {
        for (u32 i = NewCount; i < oldCount; ++i)
        {
            device.destroySemaphore(FrameCompleteSemaphores[i]);
        }
        FrameCompleteSemaphores.resize(NewCount);
    }
}

void VulkanSwapchain::ReleaseCommandResources()
{
    vk::Device device = Core->GetDevice();
    for (u32 i = 0; i < FrameCommandLists.size(); ++i)
    {
        FreeCommandBuffers(i);
    }
}

static vk::SurfaceFormat2KHR SelectOptimalFormat(const eastl::vector<vk::SurfaceFormat2KHR>& Formats)
{
    for (const auto& format: Formats)
    {
        if (format.surfaceFormat.format == vk::Format::eB8G8R8A8Srgb && format.surfaceFormat.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
        {
            return format;
        }
    }
    return Formats[0];
}

static vk::PresentModeKHR SelectOptimalPresentMode(const eastl::vector<vk::PresentModeKHR>& Modes)
{
    for (const auto& mode: Modes) { if (mode == vk::PresentModeKHR::eMailbox) return mode; }
    return vk::PresentModeKHR::eFifo;
}

bool VulkanSwapchain::SelectSurfaceFormats()
{
    CRVM_ASSERT(Surface);
    vk::PhysicalDevice physicalDevice = Core->GetPhysicalDevice();

    vk::PhysicalDeviceSurfaceInfo2KHR surfaceInfo;
    surfaceInfo.surface = Surface;
    vk::SurfaceCapabilities2KHR surfaceCaps;
    vk::Result res = physicalDevice.getSurfaceCapabilities2KHR(&surfaceInfo, &surfaceCaps);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface capabilities.");

    u32 formatCount = 0;
    res = physicalDevice.getSurfaceFormats2KHR(&surfaceInfo, &formatCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface formats.");
    eastl::vector<vk::SurfaceFormat2KHR> surfaceFormats{formatCount, vk::SurfaceFormat2KHR{}};
    res = physicalDevice.getSurfaceFormats2KHR(&surfaceInfo, &formatCount, surfaceFormats.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface formats.");

    const vk::SurfaceFormat2KHR selectedFormat = SelectOptimalFormat(surfaceFormats);
    FormatMode.ColorFormat = selectedFormat.surfaceFormat;

    u32 presentModeCount = 0;
    res = physicalDevice.getSurfacePresentModesKHR(Surface, &presentModeCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface present modes.");
    eastl::vector<vk::PresentModeKHR> surfacePresentModes{presentModeCount, vk::PresentModeKHR{}};
    res = physicalDevice.getSurfacePresentModesKHR(Surface, &presentModeCount, surfacePresentModes.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface present modes.");

    FormatMode.PresentMode = SelectOptimalPresentMode(surfacePresentModes);

    return true;
}

vk::Result VulkanSwapchain::InitializeCommandList(const u32 Frame)
{
    // Begin
    vk::CommandBuffer cbBegin;
    vk::Result res = AllocateCommandBuffer_Internal(Frame, kOrderPriorityMax, cbBegin);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to initialize swapchain commands.");

    vk::CommandBufferBeginInfo beginInfo;
    res = cbBegin.begin(beginInfo);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to initialize swapchain commands.");

    // Pipeline barrier

    // Current ColorImage: Undefined -> ColorAttachmentOptimal
    eastl::array<vk::ImageMemoryBarrier2, 2> beginBarriers{};
    vk::ImageMemoryBarrier2& colorBarrier = beginBarriers[0];
    colorBarrier.srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
    colorBarrier.srcAccessMask = vk::AccessFlagBits2::eNone;
    colorBarrier.dstStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
    colorBarrier.dstAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
    colorBarrier.oldLayout = vk::ImageLayout::eUndefined;
    colorBarrier.newLayout = vk::ImageLayout::eColorAttachmentOptimal;
    colorBarrier.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    colorBarrier.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    colorBarrier.image = GetColorImage(Frame);
    colorBarrier.subresourceRange = vk::ImageSubresourceRange{
        vk::ImageAspectFlagBits::eColor,
        0u,
        1u,
        0u,
        1u
    };

    vk::ImageMemoryBarrier2& depthBarrier = beginBarriers[1];
    depthBarrier.srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe;
    depthBarrier.srcAccessMask = vk::AccessFlagBits2::eNone;
    depthBarrier.dstStageMask = vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests;
    depthBarrier.dstAccessMask = vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite;
    depthBarrier.oldLayout = vk::ImageLayout::eUndefined;
    depthBarrier.newLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
    depthBarrier.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    depthBarrier.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    depthBarrier.image = DepthImages[Frame]->GetImage();
    depthBarrier.subresourceRange = vk::ImageSubresourceRange{
        vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil,
        0u,
        1u,
        0u,
        1u
    };

    vk::DependencyInfo beginDep;
    beginDep.imageMemoryBarrierCount = static_cast<u32>(beginBarriers.size());
    beginDep.pImageMemoryBarriers = beginBarriers.data();

    cbBegin.pipelineBarrier2(beginDep);

    vk::RenderingAttachmentInfo colorAttachment;
    vk::RenderingAttachmentInfo depthAttachment;
    vk::RenderingInfo clearPass;
    FillRenderingInfo(colorAttachment, depthAttachment, clearPass, RenderBeginOp::Clear);

    cbBegin.beginRendering(&clearPass);
    cbBegin.endRendering();

    auto endResult = cbBegin.end();
    CRVM_LOG_RETURN_IF(endResult != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to initialize swapchain commands.");

    // END
    vk::CommandBuffer cbEnd;
    res = AllocateCommandBuffer_Internal(Frame, kOrderPriorityMin, cbEnd);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to initialize swapchain commands.");
    res = cbEnd.begin(beginInfo);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to initialize swapchain commands.");

    eastl::array<vk::ImageMemoryBarrier2, 2> blitBarriers{};

    // Current ColorImage: ColorAttachmentOptimal -> TransferSrc
    vk::ImageMemoryBarrier2& colorToTransferSrc = blitBarriers[0];
    colorToTransferSrc.srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
    colorToTransferSrc.srcAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
    colorToTransferSrc.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
    colorToTransferSrc.dstAccessMask = vk::AccessFlagBits2::eTransferRead;
    colorToTransferSrc.oldLayout = vk::ImageLayout::eColorAttachmentOptimal;
    colorToTransferSrc.newLayout = vk::ImageLayout::eTransferSrcOptimal;
    colorToTransferSrc.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    colorToTransferSrc.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    colorToTransferSrc.image = GetColorImage(Frame);
    colorToTransferSrc.subresourceRange = vk::ImageSubresourceRange{
        vk::ImageAspectFlagBits::eColor,
        0u, 1u, 0u, 1u
    };

    vk::ImageMemoryBarrier2& framebufferToTransferDst = blitBarriers[1];
    framebufferToTransferDst.srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
    framebufferToTransferDst.srcAccessMask = vk::AccessFlagBits2::eNone;
    framebufferToTransferDst.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
    framebufferToTransferDst.dstAccessMask = vk::AccessFlagBits2::eTransferWrite;
    framebufferToTransferDst.oldLayout = vk::ImageLayout::eUndefined;
    framebufferToTransferDst.newLayout = vk::ImageLayout::eTransferDstOptimal;
    framebufferToTransferDst.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    framebufferToTransferDst.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    framebufferToTransferDst.image = GetFramebufferImage(LastAcquiredImage);
    framebufferToTransferDst.subresourceRange = vk::ImageSubresourceRange{
        vk::ImageAspectFlagBits::eColor,
        0u, 1u, 0u, 1u
    };

    vk::DependencyInfo blitDep;
    blitDep.imageMemoryBarrierCount = static_cast<u32>(blitBarriers.size());
    blitDep.pImageMemoryBarriers = blitBarriers.data();

    cbEnd.pipelineBarrier2(blitDep);

    constexpr vk::ImageSubresourceLayers subresourceLayers{vk::ImageAspectFlagBits::eColor, 0, 0, 1};
    constexpr vk::Offset3D offset{0, 0, 0};
    vk::ImageBlit2 region{};
    region.srcSubresource = subresourceLayers;
    region.srcOffsets[0] = offset;
    region.srcOffsets[1] = vk::Offset3D{static_cast<i32>(CurrentExtent.width), static_cast<i32>(CurrentExtent.height), 1};
    region.dstSubresource = subresourceLayers;
    region.dstOffsets[0] = offset;
    region.dstOffsets[1] = vk::Offset3D{static_cast<i32>(CurrentExtent.width), static_cast<i32>(CurrentExtent.height), 1};

    vk::BlitImageInfo2 blitInfo{};
    blitInfo.srcImage = GetColorImage(Frame);
    blitInfo.srcImageLayout = vk::ImageLayout::eTransferSrcOptimal;
    blitInfo.dstImage = GetFramebufferImage(LastAcquiredImage);
    blitInfo.dstImageLayout = vk::ImageLayout::eTransferDstOptimal;
    blitInfo.regionCount = 1;
    blitInfo.pRegions = &region;
    blitInfo.filter = vk::Filter::eNearest;

    cbEnd.blitImage2(blitInfo);

    vk::ImageMemoryBarrier2 framebufferToPresent;
    framebufferToPresent.srcStageMask = vk::PipelineStageFlagBits2::eTransfer;
    framebufferToPresent.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
    framebufferToPresent.dstStageMask = vk::PipelineStageFlagBits2::eBottomOfPipe;
    framebufferToPresent.dstAccessMask = vk::AccessFlagBits2::eNone;
    framebufferToPresent.oldLayout = vk::ImageLayout::eTransferDstOptimal;
    framebufferToPresent.newLayout = vk::ImageLayout::ePresentSrcKHR;
    framebufferToPresent.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    framebufferToPresent.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    framebufferToPresent.image = GetFramebufferImage(LastAcquiredImage);
    framebufferToPresent.subresourceRange = vk::ImageSubresourceRange{
        vk::ImageAspectFlagBits::eColor,
        0u, 1u, 0u, 1u
    };

    vk::DependencyInfo endDep;
    endDep.imageMemoryBarrierCount = 1;
    endDep.pImageMemoryBarriers = &framebufferToPresent;

    cbEnd.pipelineBarrier2(endDep);

    endResult = cbEnd.end();
    CRVM_LOG_RETURN_IF(endResult != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to end command recording.");

    return vk::Result::eSuccess;
}

void VulkanSwapchain::FreeCommandBuffers(const u32 Frame)
{
    auto& cmdBuffers = FrameCommandLists[Frame].CommandBuffers;
    if (cmdBuffers.size() == 0) return;
    eastl::vector<vk::CommandBuffer> buffers{};
    buffers.resize(cmdBuffers.size());
    eastl::transform(cmdBuffers.begin(),
                     cmdBuffers.end(),
                     buffers.begin(),
                     [](const FrameCommandList::OrderedBuffer& Buffer) {
                         return Buffer.Cb;
                     });

    const vk::Device device = Core->GetDevice();
    device.freeCommandBuffers(Core->GetFrameCommandPool(Frame), static_cast<u32>(buffers.size()), buffers.data());
    cmdBuffers.clear();
}

vk::Result VulkanSwapchain::AllocateCommandBuffer_Internal(const u32 Frame, const i32 Priority, vk::CommandBuffer& OutCmdBuf)
{
    vk::CommandBufferAllocateInfo info;
    info.commandPool = Core->GetFrameCommandPool(Frame);
    info.commandBufferCount = 1;

    vk::Device device = Core->GetDevice();
    vk::CommandBuffer Cb;
    vk::Result res = device.allocateCommandBuffers(&info, &Cb);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, res, VulkanLogger, kError, "Failed to allocate command buffer.");
    FrameCommandLists[Frame].CommandBuffers.emplace_back(FrameCommandList::OrderedBuffer{Priority, Cb});
    OutCmdBuf = Cb;
    return vk::Result::eSuccess;
}
}
