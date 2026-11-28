// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "shaders/TestStruct.h"

#include "EASTL/hash_map.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/variant.h"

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

static_assert(sizeof(Shader::TestStruct) == 8);

VulkanCore::~VulkanCore()
{
    Teardown();
}

RenderError VulkanCore::Initialize(const RenderCoreCreateParams& Params)
{
    CRVM_ASSERT(Params.EventHandler);
    CRVM_ASSERT(Params.MainWindow);
    CRVM_ASSERT(Params.FileProvider);

    EventBus = Params.EventHandler;
    FileProvider = Params.FileProvider;

    if (!InitInstance())
    {
        Teardown();
        return RenderError::InitializationFailed;
    }

    if (!SelectPhysicalDevice())
    {
        Teardown();
        return RenderError::InitializationFailed;
    }

    vk::SurfaceKHR MainSurface = Util::CreateWindowSurface(Instance, Params.MainWindow);
    if (!SelectSurfaceFormats(MainSurface))
    {
        Instance.destroySurfaceKHR(MainSurface);
        Teardown();
        return RenderError::InitializationFailed;
    }

    eastl::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
    auto queueManagerRes = QueueManager::Create(PhysicalDevice, MainSurface, queueCreateInfos);
    if (!queueManagerRes.has_value())
    {
        Instance.destroySurfaceKHR(MainSurface);
        Teardown();
        return queueManagerRes.error();
    }
    QueueManager = eastl::move(queueManagerRes.value());

    auto& scElement = Swapchains.emplace_back_unsorted(Params.MainWindow->GetHandle(),
                                                       VulkanSwapchain::CreateUninitializedSwapchain(this, MainSurface));

    if (auto deviceRes = InitDevice(queueCreateInfos); deviceRes != RenderError::Success)
    {
        Teardown();
        return deviceRes;
    }

    if (!InitAllocator())
    {
        Teardown();
        return RenderError::InitializationFailed;
    }

    auto bindlessRes = VulkanBindlessManager::Create(this);
    if (!bindlessRes.has_value())
    {
        Teardown();
        return bindlessRes.error();
    }
    BindlessManager = eastl::make_unique<VulkanBindlessManager>(eastl::move(bindlessRes.value()));

    auto shaderCacheResult = VulkanShaderCache::Create(Device, FileProvider, Params.ShaderIncludePaths);
    if (!shaderCacheResult.has_value())
    {
        Teardown();
        return shaderCacheResult.error();
    }
    ShaderCache = eastl::make_unique<VulkanShaderCache>(eastl::move(shaderCacheResult.value()));

    bool swapchainInitialized = scElement.second.Initialize(VulkanSwapchainCreateParams{
        .Instance = Instance,
        .Core = this,
        .Window = Params.MainWindow,
        .GraphicsQueue = QueueManager.GetFamily(QueueRole::Graphics),
        .PresentQueue = QueueManager.GetFamily(QueueRole::Present)
    });

    if (!swapchainInitialized)
    {
        Teardown();
        return RenderError::InitializationFailed;
    }

    EventBus->Subscribe<OS::WindowFramebufferResizeEvent>(
        [this](const OS::WindowFramebufferResizeEvent& Event)-> bool {
            return this->HandleFramebufferResized(Event);
        },
        Event::GlobalEventCategory::First);
    EventBus->Subscribe<OS::WindowCloseEvent>(
        [this](const OS::WindowCloseEvent& Event)-> bool {
            return this->HandleWindowClosed(Event);
        },
        Event::GlobalEventCategory::First);

    // TEMP TESTING
    BufferCreateParams bufferParams;
    bufferParams.Usage = vk::BufferUsageFlagBits::eUniformBuffer | vk::BufferUsageFlagBits::eShaderDeviceAddress;
    bufferParams.Core = this;
    bufferParams.Access = BufferAccess::Bindless;
    bufferParams.IsDedicated = false;
    u32 graphicsFamily[1]{};
    graphicsFamily[0] = QueueManager.GetFamily(QueueRole::Graphics);
    bufferParams.QueueFamilies = {graphicsFamily, 1};
    bufferParams.SizeBytes = sizeof(Shader::TestStruct);
    auto bufferRes = VulkanBuffer::Create(bufferParams);
    CRVM_ASSERT(bufferRes.has_value());
    DrawData = eastl::make_unique<VulkanBuffer>(eastl::move(bufferRes.value()));

    Initialized = true;
    return RenderError::Success;
}

RenderError VulkanCore::InitializeWindow(OS::Window* Window)
{
    if (Swapchains.contains(Window->GetHandle()))
    {
        return RenderError::AlreadyInitialized;
    }

    VulkanSwapchainCreateParams params{
        .Instance = Instance,
        .Core = this,
        .Window = Window,
        .GraphicsQueue = QueueManager.GetFamily(QueueRole::Graphics),
        .PresentQueue = QueueManager.GetFamily(QueueRole::Present)
    };

    Swapchains.emplace_back_unsorted(Window->GetHandle(), VulkanSwapchain::CreateInitializedSwapchain(params));

    return RenderError::Success;
}

RenderError VulkanCore::BeginFrame(OS::WindowHandle Window)
{
    auto it = Swapchains.find(Window);
    CRVM_LOG_RETURN_IF(it == Swapchains.end(),
                       RenderError::InvalidHandle,
                       VulkanLogger,
                       kError,
                       "Invalid window handle passed to RenderDevice::BeginFrame()");

    VulkanSwapchain& swapchain = it->second;

    vk::Result res = swapchain.WaitForFence();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    if (swapchain.IsMinimized()) return RenderError::WindowMinimized;

    if (swapchain.IsOutOfDate())
    {
        if (swapchain.CreateOrRecreateSwapchain() == RenderError::WindowMinimized)
        {
            return RenderError::WindowMinimized;
        }
    }

    res = swapchain.AcquireImage();
    if (res == vk::Result::eErrorOutOfDateKHR)
    {
        return RenderError::SwapchainOOD;
    }
    else if (res != vk::Result::eSuccess && res != vk::Result::eSuboptimalKHR)
    {
        CRVM_ASSERT_MSG(false, "BeginFrame() failed.");
        return RenderError::InternalError;
    }

    res = swapchain.Reset();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    res = swapchain.InitializeCommandList();
    CRVM_ASSERT(res == vk::Result::eSuccess);

    BindlessManager->UpdateAndFlushDescriptors(); // TODO: this is wrong place/timing. Swapchain refactor will consolidate ordering of frame ops

    return RenderError::Success;
}

ResultValue<CommandBuffer> VulkanCore::AllocateCommandBuffer(OS::WindowHandle Window, i32 Priority)
{
    auto it = Swapchains.find(Window);
    CRVM_LOG_RETURN_IF(it == Swapchains.end(),
                       ResultError(RenderError::InvalidHandle),
                       VulkanLogger,
                       kError,
                       "Invalid window handle passed to RenderDevice::AllocateCommandBuffer()");

    VulkanSwapchain& swapchain = it->second;

    if (swapchain.IsMinimized()) return ResultError(RenderError::WindowMinimized);
    if (swapchain.IsOutOfDate()) return ResultError(RenderError::SwapchainOOD);

    vk::CommandBuffer cb;
    vk::Result res = swapchain.AllocateCommandBuffer(Priority, cb);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    return CommandBuffer{eastl::make_unique<CommandBufferImpl>(VulkanCommandBuffer{this, &swapchain, cb})};
}

RenderError VulkanCore::EndFrame(OS::WindowHandle Window)
{
    auto it = Swapchains.find(Window);
    CRVM_LOG_RETURN_IF(it == Swapchains.end(),
                       RenderError::InvalidHandle,
                       VulkanLogger,
                       kError,
                       "Invalid window handle passed to RenderDevice::EndFrame()");

    VulkanSwapchain& swapchain = it->second;

    vk::Result res = swapchain.CompleteFrame(QueueManager.Get(QueueRole::Graphics), QueueManager.Get(QueueRole::Present));
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "EndFrame failed.");
    return RenderError::Success;
}

ResultValue<ShaderHandle> VulkanCore::ShaderCreate(const eastl::string& Name)
{
    auto result = ShaderCache->GetOrCreateShader(Name);
    if (result.has_value())
    {
        return result.value()->Handle;
    }
    return ResultError(RenderError::InternalError);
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
    CRVM_LOG_RETURN_IF(!pipelineRes.has_value(), ResultError(RenderError::InternalError), VulkanLogger, kError, "Pipeline creation failed.");

    auto [it, success] = Pipelines.try_emplace(pipelineRes.value().GetHandle(), eastl::move(pipelineRes.value()));
    CRVM_ASSERT(success);

    return it->second.GetHandle();
}

ResultValue<ImageHandle> VulkanCore::ImageCreate(Size2D Size, Format Format, ImageUsageFlags Usage)
{
    return ImageCreate(Size3D{Size.X, Size.Y, 1}, Format, Usage);
}

ResultValue<ImageHandle> VulkanCore::ImageCreate(Size3D Size, Format Format, ImageUsageFlags Usage)
{
    ImageCreateParams params{};
    params.Core = this;
    params.Format = Util::ToVulkanType(Format);
    params.Usage = Util::ToVulkanType(Usage);
    params.Extent = Util::ToVulkanType(Size);

    eastl::array<u32, 2> queueFamilies = {QueueManager.GetFamily(QueueRole::Graphics), QueueManager.GetFamily(QueueRole::Transfer)};
    params.QueueFamilies = Usage & ImageUsageFlagBits::TransferMask
                               ? queueFamilies
                               : eastl::span<u32>{queueFamilies.data(), 1};

    auto imgResult = BindlessManager->CreateImage(params);
    if (!imgResult.has_value()) return ResultError(imgResult.error());

    return imgResult.value();
}

void VulkanCore::ImageDestroy(ImageHandle Image)
{
    BindlessManager->DestroyImage(Image);
}

RenderError VulkanCore::ImageFillFromMemorySync(ImageHandle Image, ByteView Data, Format DataFormat)
{
    VulkanImage* image = BindlessManager->GetImage(Image);
    if (!image) return RenderError::ResourceNotFound;

    const vk::Format format = Util::ToVulkanType(DataFormat);
    if (format != vk::Format::eUndefined && format != image->GetFormat())
        CRVM_LOG(VulkanLogger, kWarning, "Filling an image with format mismatch.");

    BufferCreateParams params;
    params.Core = this;
    VulkanQueue* transferQueue = QueueManager.Get(QueueRole::Transfer);
    CRVM_ASSERT(transferQueue);
    eastl::array<u32, 1> transferFamily = {transferQueue->GetFamily()};
    params.QueueFamilies = transferFamily;
    params.SizeBytes = Data.size();
    params.Usage = vk::BufferUsageFlagBits::eTransferSrc;
    params.Access = BufferAccess::Staging;

    auto bufferRes = VulkanBuffer::Create(params);
    CRVM_LOG_RETURN_IF(!bufferRes.has_value(), RenderError::InternalError, VulkanLogger, kError, "Failed to upload to image");
    VulkanBuffer buffer = eastl::move(bufferRes.value());

    void* staging = buffer.GetMapped();
    CRVM_ASSERT(staging);
    std::memcpy(staging, Data.data(), Data.size());
    buffer.Flush();

    vk::CommandPoolCreateInfo poolInfo{};
    poolInfo.queueFamilyIndex = transferFamily[0];
    poolInfo.flags = vk::CommandPoolCreateFlagBits::eTransient;
    auto commandPoolRes = Device.createCommandPool(poolInfo);
    CRVM_LOG_RETURN_IF(!commandPoolRes.has_value(), RenderError::InternalError, VulkanLogger, kError, "Failed to upload to image");
    vk::CommandPool pool = commandPoolRes.value;

    vk::CommandBufferAllocateInfo cmdInfo{};
    cmdInfo.commandPool = pool;
    cmdInfo.commandBufferCount = 1;

    vk::CommandBuffer cmdBuf;
    vk::Result res = Device.allocateCommandBuffers(&cmdInfo, &cmdBuf);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to upload to image");

    vk::CommandBufferBeginInfo beginInfo{};
    res = cmdBuf.begin(beginInfo);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to upload to image");

    vk::ImageMemoryBarrier2 barrier{};
    barrier.srcStageMask = vk::PipelineStageFlagBits2::eNone;
    barrier.srcAccessMask = vk::AccessFlagBits2::eNone;
    barrier.dstStageMask = vk::PipelineStageFlagBits2::eCopy;
    barrier.dstAccessMask = vk::AccessFlagBits2::eTransferWrite;
    barrier.oldLayout = vk::ImageLayout::eUndefined;
    barrier.newLayout = vk::ImageLayout::eTransferDstOptimal;
    barrier.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
    barrier.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
    barrier.image = image->GetImage();
    barrier.subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1};

    vk::DependencyInfo dependencyInfo{};
    dependencyInfo.imageMemoryBarrierCount = 1;
    dependencyInfo.pImageMemoryBarriers = &barrier;

    cmdBuf.pipelineBarrier2(&dependencyInfo);

    vk::BufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1};
    region.imageOffset = vk::Offset3D{ 0, 0, 0 };
    region.imageExtent = image->GetExtent();

    cmdBuf.copyBufferToImage(buffer.GetBuffer(), image->GetImage(), vk::ImageLayout::eTransferDstOptimal, 1, &region);

    barrier.srcStageMask = vk::PipelineStageFlagBits2::eCopy;
    barrier.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
    barrier.dstStageMask = vk::PipelineStageFlagBits2::eNone;
    barrier.dstAccessMask = vk::AccessFlagBits2::eNone;
    barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
    barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;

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

    res = transferQueue->Submit(submitInfo, fence);
    CRVM_ASSERT(res == vk::Result::eSuccess);

    Device.waitForFences(1, &fence, true, kMaxTimeout);

    Device.destroyFence(fence);
    Device.destroyCommandPool(pool);

    return RenderError::Success;
}

ResultValue<Shader::TextureAccessor> VulkanCore::CreateAccessorData(ImageHandle Image, SamplerPreset Sampler)
{
    VulkanImage* image = BindlessManager->GetImage(Image);
    CRVM_LOG_RETURN_IF(!image, ResultError(RenderError::ResourceNotFound), VulkanLogger, kError, "Image resource does not exist");
    u32 ImageSlot = BindlessManager->GetBindlessImageIndex(Image, BindlessAccess::Sampled);
    u32 SamplerSlot = BindlessManager->GetBindlessSamplerIndex(Sampler);
    return Shader::TextureAccessor{ImageSlot, SamplerSlot};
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

void* VulkanCore::TEST_Test2GetDrawDataDeviceAddr() const
{
    return reinterpret_cast<void*>(DrawData->GetDeviceAddress());
}

void VulkanCore::TEST_Test2ShaderInfo(ImageHandle Image, SamplerPreset Sampler)
{
    auto res = CreateAccessorData(Image, Sampler);
    if (!res.has_value()) return;
    Shader::TextureAccessor* accessor = &res.value();
    void* pMapped = DrawData->GetMapped();
    CRVM_ASSERT(pMapped);
    std::memcpy(pMapped, accessor, sizeof(Shader::TextureAccessor));
    DrawData->Flush();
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

bool VulkanCore::SelectSurfaceFormats(vk::SurfaceKHR Surface)
{
    CRVM_ASSERT(Surface);
    CRVM_ASSERT(PhysicalDevice);

    vk::PhysicalDeviceSurfaceInfo2KHR surfaceInfo;
    surfaceInfo.surface = Surface;
    vk::SurfaceCapabilities2KHR surfaceCaps;
    vk::Result res = PhysicalDevice.getSurfaceCapabilities2KHR(&surfaceInfo, &surfaceCaps);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface capabilities.");

    u32 formatCount = 0;
    res = PhysicalDevice.getSurfaceFormats2KHR(&surfaceInfo, &formatCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface formats.");
    eastl::vector<vk::SurfaceFormat2KHR> surfaceFormats{formatCount, vk::SurfaceFormat2KHR{}};
    res = PhysicalDevice.getSurfaceFormats2KHR(&surfaceInfo, &formatCount, surfaceFormats.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface formats.");

    const vk::SurfaceFormat2KHR selectedFormat = SelectOptimalFormat(surfaceFormats);
    SurfaceInfo.ColorFormat = selectedFormat.surfaceFormat;

    u32 presentModeCount = 0;
    res = PhysicalDevice.getSurfacePresentModesKHR(Surface, &presentModeCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface present modes.");
    eastl::vector<vk::PresentModeKHR> surfacePresentModes{presentModeCount, vk::PresentModeKHR{}};
    res = PhysicalDevice.getSurfacePresentModesKHR(Surface, &presentModeCount, surfacePresentModes.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, false, VulkanLogger, kError, "Failed to get surface present modes.");

    SurfaceInfo.PresentMode = SelectOptimalPresentMode(surfacePresentModes);

    static constexpr eastl::array<vk::Format, 2> kDepthFormats{
        vk::Format::eD32SfloatS8Uint,
        vk::Format::eD24UnormS8Uint
    };
    bool depthStencilFound = false;
    for (const auto depthFormat: kDepthFormats)
    {
        vk::FormatProperties props = PhysicalDevice.getFormatProperties(depthFormat);
        if (props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment)
        {
            SurfaceInfo.DepthStencilFormat = depthFormat;
            depthStencilFound = true;
            break;
        }
    }
    CRVM_ASSERT_MSG(depthStencilFound, "Depth/Stencil formats unsupported!");
    return true;
}

RenderError VulkanCore::InitDevice(const eastl::vector<vk::DeviceQueueCreateInfo>& QueueCreateInfos)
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
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
    eastl::vector<vk::ExtensionProperties> properties(propertyCount, vk::ExtensionProperties{});
    res = PhysicalDevice.enumerateDeviceExtensionProperties(nullptr, &propertyCount, properties.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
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
                           RenderError::NotSupported,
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
    if (requiredUnsupported) return RenderError::NotSupported;

    info.pNext = &enabledFeatures.get<vk::PhysicalDeviceFeatures2>();

    if (vk::ResultValue result = PhysicalDevice.createDevice(info);
        result.has_value())
    {
        Device = result.value;
    }
    else
    {
        return RenderError::InitializationFailed;
    }
    VulkanDispatch.init(Device);

    QueueManager.BindQueues(Device);

    return RenderError::Success;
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

void VulkanCore::Teardown()
{
    if (Device)
    {
        const vk::Result res = Device.waitIdle();
        CRVM_ASSERT(res == vk::Result::eSuccess);

        DrawData.reset();

        Pipelines.clear();
        ShaderCache.reset();
        BindlessManager.reset();

        if (Allocator)
        {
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

bool VulkanCore::HandleFramebufferResized(const OS::WindowFramebufferResizeEvent& Event)
{
    if (auto it = Swapchains.find(Event.Window); it != Swapchains.end())
    {
        it->second.OnWindowResized(Event.Width, Event.Height);
    }
    return true;
}

bool VulkanCore::HandleWindowClosed(const OS::WindowCloseEvent& Event)
{
    const vk::Result res = Device.waitIdle();
    CRVM_ASSERT(res == vk::Result::eSuccess);
    if (Swapchains.contains(Event.Window))
    {
        Swapchains.erase(Event.Window);
    }
    return true;
}

eastl::vector<u8> VulkanCore::LoadPipelineCacheData() const
{
    return {}; // TODO : IO pipeline cache
}
}
