// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/hash_map.h"
#include "EASTL/set.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/variant.h"
#include "EASTL/vector_set.h"

#include "vma/vk_mem_alloc.h"
module Rendering:VulkanCoreImpl;
import vulkan;
import :VulkanCore;
import :VulkanBuffer;
import :CommandBufferImpl;
import :VulkanCommandBuffer;
import :VulkanSwapchain;
import :VulkanUtils;
import Build;


namespace Corvorium::Rendering::Vulkan {
VulkanCore::~VulkanCore()
{
    Teardown();
}

bool VulkanCore::Initialize(const RenderCreateParams& Params)
{
    if (!InitInstance())
    {
        Teardown();
        return false;
    }

    Params.CreatedEvent.RenderCtx = Instance;

    if (!SelectPhysicalDevice())
    {
        Teardown();
        return false;
    }

    eastl::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
    auto queueManagerRes = QueueManager::Create(Instance, PhysicalDevice, queueCreateInfos);
    if (!queueManagerRes.has_value())
    {
        Teardown();
        return false;
    }
    QueueManager = eastl::move(queueManagerRes.value());

    if (auto deviceRes = InitDevice(queueCreateInfos); deviceRes != RenderResult::Success)
    {
        Teardown();
        return false;
    }

    if (!InitAllocator())
    {
        Teardown();
        return false;
    }

    if (!InitFrameData())
    {
        Teardown();
        return false;
    }

    auto bindlessRes = VulkanBindlessManager::Create(this);
    if (!bindlessRes.has_value())
    {
        Teardown();
        return false;
    }
    BindlessManager = eastl::make_unique<VulkanBindlessManager>(eastl::move(bindlessRes.value()));

    auto bufferRes = VulkanBufferManager::Create(this);
    if (!bufferRes.has_value())
    {
        Teardown();
        return false;
    }
    BufferManager = eastl::make_unique<VulkanBufferManager>(eastl::move(bufferRes.value()));

    auto shaderCacheResult = VulkanShaderCache::Create(Device, Params.ShaderIncludePaths);
    if (!shaderCacheResult.has_value())
    {
        Teardown();
        return false;
    }
    ShaderCache = eastl::make_unique<VulkanShaderCache>(eastl::move(shaderCacheResult.value()));

    return true;
}

bool VulkanCore::OnWindowOpened(const Windowing::WindowOpenEvent& Event)
{
    CRVM_ASSERT_MSG(!Swapchains.contains(Event.WindowId), "Attempted to create a window via event for existing swapchain");

    VulkanSwapchainCreateParams params{
        .Instance = Instance,
        .Core = this,
        .Surface = vk::SurfaceKHR(static_cast<VkSurfaceKHR>(Event.Surface)),
        .GraphicsQueue = QueueManager.GetFamily(QueueRole::Graphics),
        .PresentQueue = QueueManager.GetFamily(QueueRole::Present)
    };

    auto scRes = VulkanSwapchain::Create(params);
    CRVM_ASSERT_MSG(scRes.has_value(), "Failed to create swapchain");
    Swapchains.emplace_back_unsorted(Event.WindowId, eastl::move(scRes.value()));

    return true;
}

bool VulkanCore::OnFramebufferResized(const Windowing::WindowFramebufferResizeEvent& Event)
{
    if (auto it = Swapchains.find(Event.WindowId); it != Swapchains.end())
    {
        it->second.OnWindowResized(Event.Width, Event.Height);
    }
    return false;
}

bool VulkanCore::OnWindowClosed(const Windowing::WindowCloseEvent& Event)
{
    const vk::Result res = Device.waitIdle();
    CRVM_ASSERT(res == vk::Result::eSuccess);
    if (Swapchains.contains(Event.WindowId))
    {
        Swapchains.erase(Event.WindowId);
    }
    return false;
}

RenderResult VulkanCore::BeginFrame()
{
    CurrentFrame = (CurrentFrame + 1) % kMaxFramesInFlight;
    vk::Result res = Device.waitForFences(1, &FrameDatas[CurrentFrame].InFlightFence, true, kMaxTimeout);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    BindlessManager->NotifyFrameCompleted(CurrentFrame);
    BindlessManager->UpdateAndFlushDescriptors();
    BufferManager->NotifyFrameCompleted(CurrentFrame);

    FrameActiveSwapchains.clear();

    return RenderResult::Success;
}

RenderResult VulkanCore::BeginWindow(u16 Window)
{
    auto it = Swapchains.find(Window);
    CRVM_LOG_RETURN_IF(it == Swapchains.end(),
                       RenderResult::InvalidHandle,
                       VulkanLogger,
                       kWarning,
                       "Invalid window handle passed to RenderDevice::BeginWindow()");

    VulkanSwapchain& swapchain = it->second;

    if (swapchain.IsMinimized()) return RenderResult::WindowMinimized;

    if (swapchain.IsOutOfDate())
    {
        auto res = swapchain.CreateOrRecreateSwapchain();
        if (res != RenderResult::Success) return res;
    }

    vk::Result res = swapchain.AcquireImage(CurrentFrame);
    if (res == vk::Result::eErrorOutOfDateKHR)
    {
        return RenderResult::SwapchainOOD;
    }
    else if (res != vk::Result::eSuccess && res != vk::Result::eSuboptimalKHR)
    {
        CRVM_ASSERT_MSG(false, "BeginFrame() failed.");
        return RenderResult::InternalError;
    }

    FrameActiveSwapchains.emplace_back(Window);
    return RenderResult::Success;
}

ResultValue<CommandBuffer> VulkanCore::AllocateCommandBuffer(const Windowing::WindowId Window, const i32 Priority)
{
    CRVM_LOG_RETURN_IF(eastl::find(FrameActiveSwapchains.begin(), FrameActiveSwapchains.end(), Window) == FrameActiveSwapchains.end(),
                       ResultError(RenderResult::NotReady),
                       VulkanLogger,
                       kWarning,
                       "Attempting to allocate command buffer for window that has not been begun. Forgot to call BeginWindow(WindowHandle)");

    auto it = Swapchains.find(Window);
    CRVM_LOG_RETURN_IF(it == Swapchains.end(),
                       ResultError(RenderResult::InvalidHandle),
                       VulkanLogger,
                       kError,
                       "Invalid window handle passed to RenderDevice::AllocateCommandBuffer()");

    VulkanSwapchain& swapchain = it->second;

    if (swapchain.IsMinimized()) return ResultError(RenderResult::WindowMinimized);
    if (swapchain.IsOutOfDate()) return ResultError(RenderResult::SwapchainOOD);

    vk::CommandBuffer cb;
    vk::Result res = swapchain.AllocateCommandBuffer(CurrentFrame, Priority, cb);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    return CommandBuffer{eastl::make_unique<CommandBufferImpl>(VulkanCommandBuffer{this, &swapchain, cb})};
}

RenderResult VulkanCore::EndFrame()
{
    BindlessManager->UpdateAndFlushDescriptors();

    // for presentation
    eastl::vector<vk::SwapchainKHR> swapchains{};
    swapchains.reserve(FrameActiveSwapchains.size());
    eastl::vector<vk::Semaphore> frameCompleteSemas{};
    frameCompleteSemas.reserve(FrameActiveSwapchains.size());
    eastl::vector<u32> imageIndices{};
    imageIndices.reserve(FrameActiveSwapchains.size());

    eastl::vector<VulkanSwapchainSubmitInfo> submitStorage{};
    submitStorage.reserve(FrameActiveSwapchains.size());

    eastl::vector<vk::SubmitInfo2> submitInfos{};
    for (auto handle: FrameActiveSwapchains)
    {
        if (!Swapchains.contains(handle)) continue;
        auto it = Swapchains.find(handle);
        const auto& back = submitStorage.emplace_back(it->second.CollectSubmitInfo(CurrentFrame));
        submitInfos.emplace_back(back.GetSubmit());
        it->second.GetPresentInfo(
            swapchains.emplace_back(),
            frameCompleteSemas.emplace_back(),
            imageIndices.emplace_back());
    }

    vk::Result res = Device.resetFences(1, &FrameDatas[CurrentFrame].InFlightFence);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to reset frame fence");

    VulkanQueue* graphicsQueue = QueueManager.Get(QueueRole::Graphics);
    res = graphicsQueue->Submit(submitInfos, FrameDatas[CurrentFrame].InFlightFence);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to submit commands");
    if (FrameActiveSwapchains.empty()) return RenderResult::Success;

    eastl::vector<vk::Result> results{};
    results.resize(FrameActiveSwapchains.size());

    vk::PresentInfoKHR presentInfo{};
    presentInfo.waitSemaphoreCount = static_cast<u32>(frameCompleteSemas.size());
    presentInfo.pWaitSemaphores = frameCompleteSemas.data();
    presentInfo.swapchainCount = static_cast<u32>(swapchains.size());
    presentInfo.pSwapchains = swapchains.data();
    presentInfo.pImageIndices = imageIndices.data();
    presentInfo.pResults = results.data();

    VulkanQueue* presentQueue = QueueManager.Get(QueueRole::Present);
    res = presentQueue->Present(presentInfo);

    for (u32 i = 0; auto handle: FrameActiveSwapchains)
    {
        if (!Swapchains.contains(handle)) continue;
        auto it = Swapchains.find(handle);
        it->second.HandlePresentResult(results[i]);
        i++;
    }

    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to present frame");

    FrameActiveSwapchains.clear();
    return RenderResult::Success;
}

void VulkanCore::GetRenderTargetFormats(Format* Color, Format* Depth) const
{
    if (Color)
    {
        *Color = Util::FromVulkanType(Config.RenderTargetFormats.Color);
    }
    if (Depth)
    {
        *Depth = Util::FromVulkanType(Config.RenderTargetFormats.DepthStencil);
    }
}

ResultValue<ShaderHandle> VulkanCore::ShaderCreate(const eastl::string& Name)
{
    const auto result = ShaderCache->GetOrCreateShader(Name);
    if (result.has_value())
    {
        return result.value()->Handle;
    }
    return ResultError(RenderResult::InternalError);
}

void VulkanCore::ShaderDestroy(const ShaderHandle Shader)
{
    ShaderCache->DestroyShader(Shader);
}

ResultValue<PipelineHandle> VulkanCore::PipelineCreate(const GraphicsPipelineCreateParams& Params)
{
    VulkanGraphicsPipelineCreateParams internalParams{};
    internalParams.Core = this;
    internalParams.ShaderCache = ShaderCache.get();
    internalParams.PipelineCache = {nullptr};
    internalParams.Layout = BindlessManager->GetPipelineLayout();
    internalParams.External = Params;

    ResultValue<VulkanPipeline> pipelineRes = VulkanPipeline::CreateGraphics(internalParams);
    CRVM_LOG_RETURN_IF(!pipelineRes.has_value(), ResultError(RenderResult::InternalError), VulkanLogger, kError, "Pipeline creation failed.");

    auto [it, success] = Pipelines.try_emplace(pipelineRes.value().GetHandle(), eastl::move(pipelineRes.value()));
    CRVM_ASSERT(success);

    return it->second.GetHandle();
}

ResultValue<ImageHandle> VulkanCore::ImageCreate(const Size2Du Size, const Format Format, const ImageUsageFlags Usage)
{
    return ImageCreate(Size3Du{Size.X, Size.Y, 1}, Format, Usage);
}

ResultValue<ImageHandle> VulkanCore::ImageCreate(const Size3Du Size, const Format Format, const ImageUsageFlags Usage)
{
    ImageCreateParams params{};
    params.Core = this;
    params.Format = Util::ToVulkanType(Format);
    params.Usage = Util::ToVulkanType(Usage);
    params.Extent = Util::ToVulkanExtent(Size);

    eastl::array<u32, 2> queueFamilies = {
        QueueManager.GetFamily(QueueRole::Graphics), QueueManager.GetFamily(QueueRole::Transfer)
    };
    params.QueueFamilies = Usage & ImageUsageFlagBits::TransferMask
                               ? queueFamilies
                               : eastl::span<u32>{queueFamilies.data(), 1};

    auto imgResult = BindlessManager->CreateImage(params);
    if (!imgResult.has_value()) return ResultError(imgResult.error());

    return imgResult.value();
}

void VulkanCore::ImageDestroy(const ImageHandle Image)
{
    BindlessManager->DestroyImage(Image, CurrentFrame);
}

RenderResult VulkanCore::ImageUploadBatchSync(const eastl::span<ImageUpload> Uploads, eastl::vector<RenderResult>& Results)
{
    if (Uploads.empty()) return RenderResult::Success;
    Results.clear();
    Results.resize(Uploads.size(), RenderResult::Success);

    // TODO: all uploads/readbacks should go through a shared source, managing this better than a temporary transient pool
    vk::CommandPoolCreateInfo poolInfo{};
    poolInfo.flags = vk::CommandPoolCreateFlagBits::eTransient;
    poolInfo.queueFamilyIndex = QueueManager.GetFamily(QueueRole::Transfer);
    auto commandPoolRes = Device.createCommandPool(poolInfo);
    CRVM_LOG_RETURN_IF(!commandPoolRes.has_value(), RenderResult::InternalError, VulkanLogger, kError, "Failed to upload to image");
    vk::CommandPool pool = commandPoolRes.value;

    vk::CommandBufferAllocateInfo cmdInfo{};
    cmdInfo.commandPool = pool;
    cmdInfo.commandBufferCount = 1;

    vk::CommandBuffer cmdBuf;
    vk::Result res = Device.allocateCommandBuffers(&cmdInfo, &cmdBuf);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to upload to image");

    vk::CommandBufferBeginInfo beginInfo{};
    res = cmdBuf.begin(beginInfo);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to upload to image");

    u64 stagingSize = 0;
    for (const auto& upload : Uploads)
    {
        const u64 align = Util::FormatTexelSize(upload.DataFormat);
        stagingSize = (stagingSize + align - 1) / align * align + upload.Data.size();
    }
    auto bufferRes = VulkanBuffer::CreateStaging(this, stagingSize);
    CRVM_LOG_RETURN_IF(!bufferRes.has_value(), bufferRes.error(), VulkanLogger, kError, "Failed to upload to image");
    VulkanBuffer buffer = eastl::move(bufferRes.value());

    auto* staging = static_cast<u8*>(buffer.GetMapped());
    CRVM_ASSERT(staging);

    eastl::set<ImageHandle> imagesWithBarriers{};
    eastl::vector<vk::ImageMemoryBarrier2> barriers{};
    barriers.reserve(Uploads.size());
    eastl::vector<VulkanImage*> images{};
    images.reserve(Uploads.size());
    eastl::vector<u64> offsets{};
    offsets.reserve(Uploads.size());

    u64 stagingOffset = 0;
    for (u32 i = 0; const auto& upload : Uploads)
    {
        VulkanImage* image = BindlessManager->GetImage(upload.Image);
        images.emplace_back(image); // purposefully insert if null so images<->uploads remains 1-1
        auto& savedOffset = offsets.emplace_back(0); // same here

        if (!image)
        {
            CRVM_LOG(VulkanLogger, kError, "Image not found for upload");
            Results[i++] = RenderResult::ResourceNotFound;
            continue;
        }

        const vk::Format format = Util::ToVulkanType(upload.DataFormat);
        if (format != vk::Format::eUndefined && format != image->GetFormat())
            CRVM_LOG(VulkanLogger, kWarning, "Filling an image with format mismatch.");

        const u64 align = Util::FormatTexelSize(upload.DataFormat);
        stagingOffset += (align - stagingOffset % align) % align; // padding
        savedOffset = stagingOffset;
        std::memcpy(staging + stagingOffset, upload.Data.data(), upload.Data.size());
        stagingOffset += upload.Data.size();

        if (imagesWithBarriers.contains(upload.Image))
        {
            ++i;
            continue;
        }
        imagesWithBarriers.insert(upload.Image);
        vk::ImageMemoryBarrier2& barrier = barriers.emplace_back();
        if (upload.DiscardContents)
        {
            barrier.oldLayout = vk::ImageLayout::eUndefined;
        }
        else
        {
            barrier.oldLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
        }
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eNone;
        barrier.srcAccessMask = vk::AccessFlagBits2::eNone;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eCopy;
        barrier.dstAccessMask = vk::AccessFlagBits2::eTransferWrite;
        barrier.newLayout = vk::ImageLayout::eTransferDstOptimal;
        barrier.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
        barrier.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
        barrier.image = image->GetImage();
        barrier.subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};

        i++;
    }
    buffer.Flush();

    vk::DependencyInfo dependencyInfo{};
    dependencyInfo.imageMemoryBarrierCount = static_cast<u32>(barriers.size());
    dependencyInfo.pImageMemoryBarriers = barriers.data();

    cmdBuf.pipelineBarrier2(&dependencyInfo);

    for (u32 i = 0; const auto& upload : Uploads)
    {
        VulkanImage* image = images[i];
        if (!image)
        {
            i++;
            continue;
        }

        vk::BufferImageCopy region{};
        region.bufferOffset = offsets[i] + upload.Region.Offset.X * Util::FormatTexelSize(upload.DataFormat);
        region.bufferRowLength = upload.ImageRowLength;
        region.bufferImageHeight = 0;
        region.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
        region.imageOffset = Util::AugmentOffset(Util::ToVulkanOffset(upload.Region.Offset));
        region.imageExtent = Util::AugmentExtent(Util::ToVulkanExtent(upload.Region.Size));

        cmdBuf.copyBufferToImage(buffer.GetBuffer(), image->GetImage(), vk::ImageLayout::eTransferDstOptimal, 1, &region);
        i++;
    }

    for (auto& barrier : barriers)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eCopy;
        barrier.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eNone;
        barrier.dstAccessMask = vk::AccessFlagBits2::eNone;
        barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
        barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
    }

    cmdBuf.pipelineBarrier2(&dependencyInfo);

    res = cmdBuf.end();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    vk::FenceCreateInfo fenceInfo{};
    auto fenceRes = Device.createFence(fenceInfo);
    CRVM_ASSERT(fenceRes.has_value());

    vk::Fence fence = fenceRes.value;

    vk::CommandBufferSubmitInfo cmdSubmit{};
    cmdSubmit.commandBuffer = cmdBuf;

    vk::SubmitInfo2 submitInfo;
    submitInfo.pCommandBufferInfos = &cmdSubmit;
    submitInfo.commandBufferInfoCount = 1;

    auto* transferQueue = QueueManager.Get(QueueRole::Transfer);
    res = transferQueue->Submit({&submitInfo, 1}, fence);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    res = Device.waitForFences(1, &fence, true, kMaxTimeout);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    Device.destroyFence(fence);
    Device.destroyCommandPool(pool);

    return RenderResult::Success;
}

ResultValue<Shader::TextureAccessor> VulkanCore::CreateAccessorData(ImageHandle Image, SamplerPreset Sampler)
{
    VulkanImage* image = BindlessManager->GetImage(Image);
    CRVM_LOG_RETURN_IF(!image, ResultError(RenderResult::ResourceNotFound), VulkanLogger, kError, "Image resource does not exist");
    u32 ImageSlot = BindlessManager->GetBindlessImageIndex(Image, BindlessAccess::Sampled);
    u32 SamplerSlot = BindlessManager->GetBindlessSamplerIndex(Sampler);
    return Shader::TextureAccessor{ImageSlot, SamplerSlot};
}

ResultValue<BufferHandle> VulkanCore::BufferCreate(const BufferCreateParams& Params)
{
    return BufferManager->CreateBuffer(Params);
}

void VulkanCore::BufferDestroy(const BufferHandle Buffer)
{
    BufferManager->DestroyBuffer(Buffer, CurrentFrame);
}

RenderResult VulkanCore::BufferWriteRange(const BufferRange& Range, const ByteView Data, const BufferUploadMode Mode)
{
    return BufferManager->WriteBufferRange(Range, Data, Mode);
}

RenderResult VulkanCore::BufferIsReady(BufferHandle Handle)
{
    return RenderResult::InternalError; // Not implemented
}

ResultValue<DeviceAddress> VulkanCore::BufferGetDeviceAddress(const BufferHandle Handle)
{
    return BufferManager->GetBufferDeviceAddress(Handle, CurrentFrame);
}

const VulkanPipeline* VulkanCore::FindPipeline(PipelineHandle Pipeline)
{
    auto it = Pipelines.find(Pipeline);
    if (it != Pipelines.end())
    {
        return &it->second;
    }
    return nullptr;
}

bool VulkanCore::InitInstance()
{
    VulkanDispatch.init();
    vk::ApplicationInfo appInfo;
    appInfo.apiVersion = vk::ApiVersion14;
    appInfo.pApplicationName = ""; // TODO
    appInfo.applicationVersion = vk::makeApiVersion(0, CORVORIUM_VERSION_MAJOR, CORVORIUM_VERSION_MINOR, CORVORIUM_VERSION_PATCH);
    appInfo.pEngineName = "Corvorium Engine";
    appInfo.engineVersion = vk::makeApiVersion(0, CORVORIUM_VERSION_MAJOR, CORVORIUM_VERSION_MINOR, CORVORIUM_VERSION_PATCH);

    constexpr const char* instanceExtensions[] = {
        "VK_KHR_surface",
        "VK_KHR_get_surface_capabilities2",
#ifdef CORVORIUM_WINDOWS
        "VK_KHR_win32_surface",
#else
        "VK_KHR_wayland_surface",
#endif
#ifdef CORVORIUM_DEBUG
        "VK_EXT_debug_utils",
#endif
    };

    constexpr u32 instanceExtCount = sizeof(instanceExtensions) / sizeof(instanceExtensions[0]);


#ifdef CORVORIUM_DEBUG
    constexpr u32 instanceLayerCount = 1;
    constexpr const char* instanceLayers[] = {
        "VK_LAYER_KHRONOS_validation"
    };
#else
    constexpr u32 instanceLayerCount = 0;
    constexpr const char** instanceLayers = nullptr;
#endif

    vk::InstanceCreateInfo createInfo;
    createInfo.enabledExtensionCount = instanceExtCount;
    createInfo.ppEnabledExtensionNames = instanceExtensions;
    createInfo.enabledLayerCount = instanceLayerCount;
    createInfo.ppEnabledLayerNames = instanceLayers;
    createInfo.pApplicationInfo = &appInfo;

    const vk::ResultValue<vk::Instance> result = vk::createInstance(createInfo);
    CRVM_LOG_RETURN_IF(!result.has_value(), false, VulkanLogger, kError, "Failed to create Instance.");
    Instance = result.value;
    VulkanDispatch.init(Instance);

    vk::DebugUtilsMessengerCreateInfoEXT debugMessengerInfo;
    debugMessengerInfo.messageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT::eError | vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning;
    debugMessengerInfo.messageType = vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
                                     vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation;
    debugMessengerInfo.pfnUserCallback = Util::DebugCallback;

    if constexpr (Build::DebugBuild())
    {
        vk::Result res = Instance.createDebugUtilsMessengerEXT(&debugMessengerInfo, nullptr, &DebugMessenger);
        if (res != vk::Result::eSuccess)
            CRVM_LOG(VulkanLogger, kError, "Failed to create debug messenger.");
    }

    return true;
}

bool VulkanCore::SelectPhysicalDevice()
{
    u32 deviceCount = 0;
    vk::Result res = Instance.enumeratePhysicalDevices(&deviceCount, nullptr);
    CRVM_LOG_RETURN_IF(deviceCount == 0 || res != vk::Result::eSuccess,
                       false,
                       VulkanLogger,
                       kError,
                       "Failed to initialize device: No GPU found.");

    eastl::vector<vk::PhysicalDevice> physicalDevices{deviceCount};
    res = Instance.enumeratePhysicalDevices(&deviceCount, physicalDevices.data());

    eastl::vector<u32> deviceScores(physicalDevices.size(), 0);
    for (u32 i = 0; const auto& device: physicalDevices)
    {
        vk::PhysicalDeviceProperties2 props;
        device.getProperties2(&props);
        if (props.properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
        {
            deviceScores[i] += 1000;
        }
        else if (props.properties.deviceType == vk::PhysicalDeviceType::eIntegratedGpu)
        {
            deviceScores[i] += 100;
        }
        else if (props.properties.deviceType == vk::PhysicalDeviceType::eCpu)
        {
            deviceScores[i] += 50;
        }

        i++;
    }

    vk::PhysicalDevice chosenDevice = nullptr;
    u32 chosenScore = 0;
    for (u32 i = 0; auto score: deviceScores)
    {
        if (score > chosenScore)
        {
            chosenDevice = physicalDevices[i];
            chosenScore = score;
        }
        i++;
    }

    if (!chosenDevice) return false;

    PhysicalDevice = chosenDevice;

    SetBindlessLimits();
    Util::GetSupportedRenderTargetFormats(PhysicalDevice, Config.RenderTargetFormats.Color, Config.RenderTargetFormats.DepthStencil);

    return true;
}

void VulkanCore::SetBindlessLimits()
{
    vk::PhysicalDeviceVulkan12Properties props{};
    vk::PhysicalDeviceProperties2 deviceProperties2{};
    deviceProperties2.pNext = &props;
    PhysicalDevice.getProperties2(&deviceProperties2);

    u32 sampledImageCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindSampledImages,
                                     props.maxDescriptorSetUpdateAfterBindSampledImages);
    u32 storageImageCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindStorageImages,
                                     props.maxDescriptorSetUpdateAfterBindStorageImages);
    u32 samplerCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindSamplers, props.maxDescriptorSetUpdateAfterBindSamplers);

    Config.Bindless.SampledImageCount = eastl::min(VulkanConfig::BindlessLimits::kSampledImageMax, sampledImageCap);
    Config.Bindless.StorageImageCount = eastl::min(VulkanConfig::BindlessLimits::kStorageImageMax, storageImageCap);
    Config.Bindless.SamplerCount = eastl::min(VulkanConfig::BindlessLimits::kSamplerMax, samplerCap);

    const u32 maxResources = Config.Bindless.SampledImageCount + Config.Bindless.StorageImageCount + Config.Bindless.SamplerCount;
    if (maxResources > props.maxPerStageUpdateAfterBindResources)
    {
        Config.Bindless.SampledImageCount = (Config.Bindless.SampledImageCount * props.maxPerStageUpdateAfterBindResources) / maxResources;
        Config.Bindless.StorageImageCount = (Config.Bindless.StorageImageCount * props.maxPerStageUpdateAfterBindResources) / maxResources;
        Config.Bindless.SamplerCount = (Config.Bindless.SamplerCount * props.maxPerStageUpdateAfterBindResources) / maxResources;
    }
}

RenderResult VulkanCore::InitDevice(const eastl::vector<vk::DeviceQueueCreateInfo>& QueueCreateInfos)
{
    vk::DeviceCreateInfo info;
    info.queueCreateInfoCount = static_cast<u32>(QueueCreateInfos.size());
    info.pQueueCreateInfos = QueueCreateInfos.data();

    // Extensions

    static constexpr eastl::array<const char*, 1> reqDeviceExtNames{
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };
    static constexpr eastl::array<const char*, 8> optDeviceExtNames{
        VK_EXT_MEMORY_BUDGET_EXTENSION_NAME,
        VK_EXT_MEMORY_PRIORITY_EXTENSION_NAME,
        VK_EXT_DESCRIPTOR_HEAP_EXTENSION_NAME,
        VK_KHR_MAINTENANCE_7_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
        VK_EXT_MESH_SHADER_EXTENSION_NAME
    };

    u32 propertyCount = 0;
    vk::Result res = PhysicalDevice.enumerateDeviceExtensionProperties(nullptr, &propertyCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
    eastl::vector<vk::ExtensionProperties> properties(propertyCount, vk::ExtensionProperties{});
    res = PhysicalDevice.enumerateDeviceExtensionProperties(nullptr, &propertyCount, properties.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderResult::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
    // TODO check results

    auto isSupported = [&properties](eastl::string_view extName) -> bool {
        return eastl::find_if(properties.begin(),
                              properties.end(),
                              [&extName](const vk::ExtensionProperties& prop) {
                                  return extName == eastl::string_view{prop.extensionName.data()};
                              }) != properties.end();
    };

    for (const auto* reqExt: reqDeviceExtNames)
    {
        CRVM_LOG_RETURN_IF(!isSupported(reqExt),
                           RenderResult::NotSupported,
                           VulkanLogger,
                           kError,
                           "Required device extension not supported: {}",
                           reqExt);
        Config.DeviceExtensions.Names.insert(reqExt);
    }
    for (const auto* optExt: optDeviceExtNames)
    {
        CRVM_LOG_CONTINUE_IF(!isSupported(optExt), VulkanLogger, kWarning, "Optional device extension not supported: {}", optExt);
        Config.DeviceExtensions.Names.insert(optExt);
    }

    eastl::fixed_vector<const char*, VulkanConfig::EnabledDeviceExtensions::kMaxExtensions, false> enabledExtensions{};
    enabledExtensions.reserve(Config.DeviceExtensions.Names.size());
    for (const auto& view: Config.DeviceExtensions.Names)
    {
        enabledExtensions.emplace_back(view.data());
    }
    info.enabledExtensionCount = static_cast<u32>(enabledExtensions.size());
    info.ppEnabledExtensionNames = enabledExtensions.data();

    // Features

    Features::FeatureChain supportedFeatures{};
    PhysicalDevice.getFeatures2(&supportedFeatures.get<vk::PhysicalDeviceFeatures2>());

    Features::FeatureChain enabledFeatures{};
    bool requiredUnsupported = false;

    for (u32 i = 0; i < static_cast<u32>(Features::Features::FEATURES_COUNT); ++i)
    {
        const Features::FeatureDescription& desc = Features::kFeatures[i];
        if (desc.Access(supportedFeatures))
        {
            desc.Access(enabledFeatures) = true;
            Config.DeviceFeatures.EnabledBits[i] = true;
        }
        else if (desc.Req == Features::Requirement::Required)
        {
            CRVM_LOG(VulkanLogger, kError, "Required feature is unsupported: {}", desc.Name);
            requiredUnsupported = true;
        }
        else
        {
            CRVM_LOG(VulkanLogger, kInfo, "Optional feature is unsupported: {}", desc.Name);
        }
    }
    if (requiredUnsupported) return RenderResult::NotSupported;

    info.pNext = &enabledFeatures.get<vk::PhysicalDeviceFeatures2>();

    if (vk::ResultValue result = PhysicalDevice.createDevice(info);
        result.has_value())
    {
        Device = result.value;
    }
    else
    {
        return RenderResult::InitializationFailed;
    }
    VulkanDispatch.init(Device);

    QueueManager.BindQueues(Device);

    return RenderResult::Success;
}
#undef ENABLE_FEATURE

bool VulkanCore::InitAllocator()
{
    u32 allocatorFlags{0};

    if (Config.DeviceExtensions.IsEnabled(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;

    if (Config.DeviceExtensions.IsEnabled(VK_EXT_MEMORY_PRIORITY_EXTENSION_NAME))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_PRIORITY_BIT;

    if (Config.DeviceFeatures.IsEnabled(Features::Features::BufferDeviceAddress))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;

    allocatorFlags |= VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE4_BIT; // Promoted to Vulkan 1.3, but VMA documentation does not show ignored.
    allocatorFlags |= VMA_ALLOCATOR_CREATE_KHR_MAINTENANCE5_BIT; // Promoted to Vulkan 1.4, but VMA documentation does not show ignored.

    VmaAllocatorCreateInfo info{};
    info.flags = allocatorFlags;
    info.physicalDevice = PhysicalDevice;
    info.device = Device;
    info.preferredLargeHeapBlockSize = 0;
    info.pAllocationCallbacks = nullptr;
    info.pDeviceMemoryCallbacks = nullptr;
    info.pHeapSizeLimit = nullptr;

    vk::detail::DynamicLoader dl;
    auto vkGetInstanceProcAddr = dl.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
    auto vkGetDeviceProcAddr = dl.getProcAddress<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr");

    VmaVulkanFunctions functions{};
    functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    info.pVulkanFunctions = &functions;

    info.instance = Instance;
    info.vulkanApiVersion = vk::ApiVersion14;

    auto res = static_cast<vk::Result>(vmaCreateAllocator(&info, &Allocator));
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kCritical, "Failed to create vulkan allocator.");
    return true;
}

bool VulkanCore::InitPipelineCache()
{
    eastl::vector<u8> pipelineCacheData = LoadPipelineCacheData();

    vk::PipelineCacheCreateInfo info;
    info.initialDataSize = pipelineCacheData.size();
    info.pInitialData = pipelineCacheData.data();
    if (const auto result = Device.createPipelineCache(info); result.has_value())
    {
        PipelineCache = result.value;
        return true;
    }
    return false;
}

bool VulkanCore::InitFrameData()
{
    vk::CommandPoolCreateInfo poolInfo{};
    poolInfo.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer;
    poolInfo.queueFamilyIndex = QueueManager.GetFamily(QueueRole::Graphics);

    vk::FenceCreateInfo fenceInfo{};
    fenceInfo.flags = vk::FenceCreateFlagBits::eSignaled;

    for (auto& frame: FrameDatas)
    {
        auto poolRes = Device.createCommandPool(poolInfo);
        CRVM_LOG_RETURN_IF(!poolRes.has_value(), false, VulkanLogger, kCritical, "Failed to create frame command pool");
        frame.CmdPool = poolRes.value;
        auto fenceRes = Device.createFence(fenceInfo);
        CRVM_LOG_RETURN_IF(!fenceRes.has_value(), false, VulkanLogger, kCritical, "Failed to create frame fence");
        frame.InFlightFence = fenceRes.value;
    }
    return true;
}

void VulkanCore::Teardown()
{
    if (Device)
    {
        const vk::Result res = Device.waitIdle();
        CRVM_ASSERT(res == vk::Result::eSuccess);

        Pipelines.clear();
        ShaderCache.reset();
        BufferManager.reset();
        BindlessManager.reset();

        for (const auto& fd: FrameDatas)
        {
            Device.destroyFence(fd.InFlightFence);
            Device.destroyCommandPool(fd.CmdPool);
        }

        if (Allocator)
        {
#if 0
            char* statsStr{nullptr};
            vmaBuildStatsString(Allocator, &statsStr, false);
            CRVM_LOG(VulkanLogger, kInfo, "VMA Stats: {}", statsStr);
#endif
            vmaDestroyAllocator(Allocator);
            Allocator = nullptr;
        }

        Device.destroy();
        Device = nullptr;
    }
    Swapchains.clear();

    PhysicalDevice = nullptr;
    if (DebugMessenger)
    {
        Instance.destroyDebugUtilsMessengerEXT(DebugMessenger);
        DebugMessenger = nullptr;
    }
    if (Instance)
    {
        Instance.destroy();
        Instance = nullptr;
    }
}

eastl::vector<u8> VulkanCore::LoadPipelineCacheData() const
{
    return {}; // TODO : IO pipeline cache
}
}
