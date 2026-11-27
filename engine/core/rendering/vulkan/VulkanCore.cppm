// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/bitset.h"
#include "EASTL/fixed_hash_set.h"
#include "EASTL/hash_map.h"
#include "EASTL/vector_map.h"
#include "EASTL/string.h"

#include "vma/vk_mem_alloc.h"
export module Rendering:VulkanCore;
import vulkan;
import :RenderCore;
import :VulkanSwapchain;
import :VulkanPipeline;
import :VulkanQueue;
import :VulkanResourceManager;
import :VulkanShaderCache;

namespace Corvorium::Rendering::Vulkan {
struct VulkanConfig {
    struct BindlessLimits {
        static constexpr u32 kSampledImageMax{65536};
        u32 SampledImageCount{};
        static constexpr u32 kStorageImageMax{8192};
        u32 StorageImageCount{};
        static constexpr u32 kSamplerMax{2048};
        u32 SamplerCount{};
    } Bindless{};
    struct EnabledDeviceExtensions {
        static constexpr u32 kMaxExtensions{30};
        bool IsEnabled(eastl::string_view ExtName) const
        {
            return Names.contains(ExtName);
        }
    private:
        friend class VulkanCore;
        eastl::fixed_hash_set<eastl::string_view, kMaxExtensions, kMaxExtensions + 1, false> Names{};
    } DeviceExtensions;
    struct EnabledDeviceFeatures {
        bool IsEnabled(Features::Features Feature) const {return EnabledBits[static_cast<u32>(Feature)];}
    private:
        friend class VulkanCore;
        eastl::bitset<static_cast<u32>(Features::Features::FEATURES_COUNT)> EnabledBits{};
    } DeviceFeatures{};
};

class VulkanCore final : public IRenderCore {
public:

    VulkanCore() = default;

    // ==================================================================
    // IRenderCore override
    // ==================================================================

    ~VulkanCore() override;

    [[nodiscard]] RenderError Initialize(const RenderCoreCreateParams& Params) override;

    [[nodiscard]] bool IsInitialized() const override { return Initialized; }

    [[nodiscard]] RenderError InitializeWindow(OS::Window* Window) override;

    [[nodiscard]] RenderError BeginFrame(OS::WindowHandle Window) override;
    [[nodiscard]] ResultValue<CommandBuffer> AllocateCommandBuffer(OS::WindowHandle Window, i32 Priority) override;
    [[nodiscard]] RenderError EndFrame(OS::WindowHandle Window) override;

    [[nodiscard]] ResultValue<ShaderHandle> ShaderCreate(const eastl::string& Name) override;

    [[nodiscard]] ResultValue<PipelineHandle> PipelineCreate(const GraphicsPipelineCreateParams& Params) override;

    [[nodiscard]] inline ResultValue<ImageHandle> ImageCreate(Size2D Size, Format Format, ImageUsageFlags Usage) override;
    [[nodiscard]] ResultValue<ImageHandle> ImageCreate(Size3D Size, Format Format, ImageUsageFlags Usage) override;
    [[nodiscard]] RenderError ImageFillFromMemorySync(ImageHandle Image, ByteView Data, Format DataFormat) override;

    // ==================================================================
    // VulkanCore methods
    // ==================================================================

    [[nodiscard]] vk::Instance GetInstance() const { return Instance; }
    [[nodiscard]] vk::PhysicalDevice GetPhysicalDevice() const { return PhysicalDevice; }
    [[nodiscard]] vk::Device GetDevice() const { return Device; }
    [[nodiscard]] VmaAllocator GetAllocator() const { return Allocator; }
    [[nodiscard]] const VulkanConfig& GetConfig() const {return Config;}
    [[nodiscard]] VulkanResourceManager* GetResourceManager() const {return ResourceManager.get();}

    [[nodiscard]] const Util::SurfaceInfo& GetSurfaceInfo() const { return SurfaceInfo; };

    [[nodiscard]] const VulkanPipeline* FindPipeline(PipelineHandle Pipeline);

private:
    Event::GlobalEventBus* EventBus{nullptr};
    FileSystem::IFileProvider* FileProvider{nullptr};
    vk::Instance Instance{nullptr};
    vk::DebugUtilsMessengerEXT DebugMessenger{nullptr};
    bool Initialized{false};

    vk::PhysicalDevice PhysicalDevice{nullptr};
    vk::Device Device{nullptr};
    QueueManager QueueManager{};

    VmaAllocator Allocator{nullptr};

    VulkanConfig Config{};

    vk::PipelineCache PipelineCache{nullptr};

    Util::SurfaceInfo SurfaceInfo{};
    eastl::vector_map<OS::WindowHandle, VulkanSwapchain> Swapchains{};

    eastl::unique_ptr<VulkanResourceManager> ResourceManager{};

    eastl::unique_ptr<VulkanShaderCache> ShaderCache{};

    eastl::hash_map<PipelineHandle, VulkanPipeline, HandleHash> Pipelines{};

    [[nodiscard]] bool InitInstance();
    [[nodiscard]] bool SelectPhysicalDevice();
    [[nodiscard]] void SetBindlessLimits();
    [[nodiscard]] bool SelectSurfaceFormats(vk::SurfaceKHR Surface);
    [[nodiscard]] RenderError InitDevice(const eastl::vector<vk::DeviceQueueCreateInfo>& QueueCreateInfos);
    [[nodiscard]] bool InitAllocator();
    [[nodiscard]] bool InitPipelineCache();

    void Teardown();

    bool HandleFramebufferResized(const OS::WindowFramebufferResizeEvent& Event);
    bool HandleWindowClosed(const OS::WindowCloseEvent& Event);

    [[nodiscard]] eastl::vector<u8> LoadPipelineCacheData() const;
};
}
