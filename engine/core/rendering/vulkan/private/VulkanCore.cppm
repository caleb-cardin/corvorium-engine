// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/hash_map.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/variant.h"

#include "vma/vk_mem_alloc.h"
module Rendering:VulkanCoreImpl;
import vulkan;
import :VulkanCore;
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

    auto bindlessResult = VulkanResourceManager::CreateBindlessResources(Device, Config);
    if (!bindlessResult.has_value())
    {
        Teardown();
        return bindlessResult.error();
    }
    BindlessRes = bindlessResult.value();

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
    internalParams.Layout = BindlessRes.PipelineLayout;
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

    auto imgResult = VulkanImage::Create(params);
    if (!imgResult.has_value()) return ResultError(imgResult.error());

    auto handle = ImageHandle::New();
    auto [it, success] = Images.try_emplace(handle, eastl::move(imgResult.value()));
    CRVM_ASSERT_MSG(success, "Rendering internal error when creating image");

    return handle;
}

RenderError VulkanCore::ImageFillFromMemory(const ImageHandle Image, void* Data, const Format DataFormat, const u64 Size, const u64 Offset)
{
    if (Images.contains(Image))
    {
        auto it = Images.find(Image);
        auto& image = it->second;
        const vk::Format format = Util::ToVulkanType(DataFormat);
        if (format != vk::Format::eUndefined && format != image.GetFormat())
            CRVM_LOG(VulkanLogger, kWarning, "Filling an image with format mismatch.");
        u8* dataBegin = reinterpret_cast<u8*>(Data);
        vk::Result res = image.CopyFromMemory(ByteView{dataBegin, dataBegin + Size}, Offset);
        if (res != vk::Result::eSuccess) return RenderError::InternalError;
        return RenderError::Success;
    }
    return RenderError::ResourceNotFound;
}

RenderError VulkanCore::ImageFillFromMemory(const ImageHandle Image, const eastl::span<Color> Colors, const u64 Offset)
{
    static constexpr Format kStandardColorFormat{
        .Count = Format::ComponentCount::e4,
        .Size = Format::ComponentSize::e8,
        .Type = Format::ScalarType::U
    };
    return ImageFillFromMemory(Image, Colors.data(), kStandardColorFormat, Colors.size_bytes(), Offset);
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

    InitConfig();

    return true;
}

void VulkanCore::InitConfig()
{
    vk::PhysicalDeviceVulkan12Properties props{};
    vk::PhysicalDeviceProperties2 deviceProperties2{};
    deviceProperties2.pNext = &props;
    PhysicalDevice.getProperties2(&deviceProperties2);

    u32 sampledImageCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindSampledImages, props.maxDescriptorSetUpdateAfterBindSampledImages);
    u32 storageImageCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindStorageImages, props.maxDescriptorSetUpdateAfterBindStorageImages);
    u32 samplerCap = eastl::min(props.maxPerStageDescriptorUpdateAfterBindSamplers, props.maxDescriptorSetUpdateAfterBindSamplers);


    Config.Bindless.SampledImageCount = eastl::min(VulkanConfig::BindlessLimits::kSampledImageMax, sampledImageCap);
    Config.Bindless.StorageImageCount = eastl::min(VulkanConfig::BindlessLimits::kStorageImageMax, storageImageCap);
    Config.Bindless.SamplerCount = eastl::min(VulkanConfig::BindlessLimits::kSamplerMax, samplerCap);

    const u32 maxResources = Config.Bindless.SampledImageCount + Config.Bindless.StorageImageCount + Config.Bindless.SamplerCount;
    if (maxResources > props.maxPerStageUpdateAfterBindResources)
    {
        const f32 ratio = static_cast<f32>(props.maxPerStageUpdateAfterBindResources) / static_cast<f32>(maxResources);
        Config.Bindless.SampledImageCount = static_cast<u32>(static_cast<f32>(Config.Bindless.SampledImageCount) * ratio);
        Config.Bindless.StorageImageCount = static_cast<u32>(static_cast<f32>(Config.Bindless.StorageImageCount) * ratio);
        Config.Bindless.SamplerCount = static_cast<u32>(static_cast<f32>(Config.Bindless.SamplerCount) * ratio);
        CRVM_ASSERT(maxResources <= props.maxPerStageUpdateAfterBindResources);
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

#define ENABLE_FEATURE(_enabled, _query, _featureName) \
do { \
if (_query._featureName) { \
    _enabled._featureName = true; \
} else { \
    CRVM_LOG(VulkanLogger, kError, "Required feature not available: {}", #_featureName); \
    return RenderError::NotSupported; \
}} while (0)

RenderError VulkanCore::InitDevice(const eastl::vector<vk::DeviceQueueCreateInfo>& QueueCreateInfos)
{
    vk::DeviceCreateInfo info;
    info.queueCreateInfoCount = static_cast<u32>(QueueCreateInfos.size());
    info.pQueueCreateInfos = QueueCreateInfos.data();

    // Extensions

    constexpr eastl::array<const char*, 1> reqDeviceExtNames{
        "VK_KHR_swapchain"
    };
    constexpr const eastl::array<const char*, 9> optDeviceExtNames{
        "VK_EXT_memory_budget",
        "VK_EXT_memory_priority",
        "VK_AMD_device_coherent_memory",
        "VK_EXT_descriptor_heap",
        "VK_KHR_maintenance7",
        "VK_KHR_deferred_host_operations",
        "VK_KHR_acceleration_structure",
        "VK_KHR_ray_tracing_pipeline",
        "VK_EXT_mesh_shader"
    };

    u32 propertyCount = 0;
    vk::Result res = PhysicalDevice.enumerateDeviceExtensionProperties(nullptr, &propertyCount, nullptr);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
    eastl::vector<vk::ExtensionProperties> properties(propertyCount, vk::ExtensionProperties{});
    res = PhysicalDevice.enumerateDeviceExtensionProperties(nullptr, &propertyCount, properties.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, RenderError::InternalError, VulkanLogger, kError, "Failed to enumerate physical devices.");
    // TODO check results

    auto checkOptExtName = [optDeviceExtNames](const eastl::vector<vk::ExtensionProperties>& available) -> eastl::vector<const char*> {
        eastl::vector<const char*> extensions;
        for (const auto& prop: available)
        {
            for (const char* checkName: optDeviceExtNames)
            {
                if (std::strcmp(prop.extensionName, checkName) == 0)
                {
                    extensions.emplace_back(checkName);
                }
            }
        }
        return extensions;
    };

    eastl::vector<const char*> extensions = checkOptExtName(properties);
    extensions.insert(extensions.end(), reqDeviceExtNames.begin(), reqDeviceExtNames.end());

    info.enabledExtensionCount = static_cast<u32>(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();

    // Features

    vk::PhysicalDeviceFeatures2 coreFeatures;
    vk::PhysicalDeviceVulkan11Features features11;
    vk::PhysicalDeviceVulkan12Features features12;
    vk::PhysicalDeviceVulkan13Features features13;
    vk::PhysicalDeviceVulkan14Features features14;
    coreFeatures.pNext = &features11;
    features11.pNext = &features12;
    features12.pNext = &features13;
    features13.pNext = &features14;

    PhysicalDevice.getFeatures2(&coreFeatures);
    vk::PhysicalDeviceFeatures enabledCoreFeatures;

    vk::PhysicalDeviceVulkan11Features enabledFeatures11;
    vk::PhysicalDeviceVulkan12Features enabledFeatures12;
    enabledFeatures11.pNext = &enabledFeatures12;
    vk::PhysicalDeviceVulkan13Features enabledFeatures13;
    enabledFeatures12.pNext = &enabledFeatures13;
    vk::PhysicalDeviceVulkan14Features enabledFeatures14;
    enabledFeatures13.pNext = &enabledFeatures14;

    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, samplerAnisotropy);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, fillModeNonSolid);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, shaderInt64);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, shaderSampledImageArrayDynamicIndexing);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, shaderStorageImageArrayDynamicIndexing);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, shaderStorageImageReadWithoutFormat);
    ENABLE_FEATURE(enabledCoreFeatures, coreFeatures.features, shaderStorageImageWriteWithoutFormat);

    ENABLE_FEATURE(enabledFeatures11, features11, shaderDrawParameters);

    ENABLE_FEATURE(enabledFeatures12, features12, descriptorIndexing);
    ENABLE_FEATURE(enabledFeatures12, features12, bufferDeviceAddress);
    ENABLE_FEATURE(enabledFeatures12, features12, timelineSemaphore);
    ENABLE_FEATURE(enabledFeatures12, features12, descriptorBindingSampledImageUpdateAfterBind);
    ENABLE_FEATURE(enabledFeatures12, features12, descriptorBindingStorageImageUpdateAfterBind);
    ENABLE_FEATURE(enabledFeatures12, features12, descriptorBindingUpdateUnusedWhilePending);
    ENABLE_FEATURE(enabledFeatures12, features12, descriptorBindingPartiallyBound);
    ENABLE_FEATURE(enabledFeatures12, features12, runtimeDescriptorArray);
    ENABLE_FEATURE(enabledFeatures12, features12, shaderSampledImageArrayNonUniformIndexing);
    ENABLE_FEATURE(enabledFeatures12, features12, shaderStorageImageArrayNonUniformIndexing);
    ENABLE_FEATURE(enabledFeatures12, features12, scalarBlockLayout);

    ENABLE_FEATURE(enabledFeatures13, features13, dynamicRendering);
    ENABLE_FEATURE(enabledFeatures13, features13, synchronization2);

    ENABLE_FEATURE(enabledFeatures14, features14, maintenance5);
    ENABLE_FEATURE(enabledFeatures14, features14, maintenance6);

    info.pEnabledFeatures = &enabledCoreFeatures;
    info.pNext = &enabledFeatures11;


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

    bool allocSuccess = InitAllocator(extensions);

    return allocSuccess ? RenderError::Success : RenderError::InitializationFailed;
}
#undef ENABLE_FEATURE

bool VulkanCore::InitAllocator(const eastl::vector<const char*>& EnabledExtensionNames)
{
    u32 allocatorFlags{0};

    eastl::string_hash_map<u32> extensionMap{};
    for (const auto* extName: EnabledExtensionNames)
    {
        extensionMap.emplace(extName, 1);
    }

    if (extensionMap.contains(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;

    if (extensionMap.contains(VK_AMD_DEVICE_COHERENT_MEMORY_EXTENSION_NAME))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_AMD_DEVICE_COHERENT_MEMORY_BIT;

    if (extensionMap.contains(VK_EXT_MEMORY_PRIORITY_EXTENSION_NAME))
        allocatorFlags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_PRIORITY_BIT;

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

        Pipelines.clear();
        ShaderCache.reset();
        Swapchains.clear();

        if (BindlessRes.DescriptorSetLayout) Device.destroyDescriptorSetLayout(BindlessRes.DescriptorSetLayout);
        if (BindlessRes.PipelineLayout) Device.destroyPipelineLayout(BindlessRes.PipelineLayout);

        if (Allocator)
        {
            vmaDestroyAllocator(Allocator);
            Allocator = nullptr;
        }

        Device.destroy();
        Device = nullptr;
    }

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
