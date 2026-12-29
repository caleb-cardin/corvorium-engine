// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "shaders/SharedDef.hpp"

#include "EASTL/bitset.h"
#include "EASTL/fixed_hash_set.h"
#include "EASTL/hash_map.h"
#include "EASTL/vector_map.h"
#include "EASTL/string.h"

#include "vma/vk_mem_alloc.h"
module Rendering:VulkanCore;
import vulkan;
import :RenderCore;
import :VulkanBuffer;
import :VulkanSwapchain;
import :VulkanQueue;
import :VulkanBindlessManager;
import :VulkanBufferManager;
import :VulkanShaderCache;
import :VulkanTransferScheduler;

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
        [[nodiscard]] bool IsEnabled(Features::Features Feature) const {return EnabledBits[static_cast<u32>(Feature)];}
    private:
        friend class VulkanCore;
        eastl::bitset<static_cast<u32>(Features::Features::FEATURES_COUNT)> EnabledBits{};
    } DeviceFeatures{};
    struct DefaultFormats {
        vk::Format Color;
        vk::Format DepthStencil;
    } RenderTargetFormats;
};

class VulkanCore final : public IRenderCore {
public:

    VulkanCore() = default;

    // ==================================================================
    // IRenderCore override
    // ==================================================================

    ~VulkanCore() override;

    [[nodiscard]] bool Initialize(const RenderCreateParams& Params) override;

    bool OnWindowOpened(const Windowing::WindowOpenEvent& Event) override;
    bool OnFramebufferResized(const Windowing::WindowFramebufferResizeEvent& Event) override;
    bool OnWindowClosed(const Windowing::WindowCloseEvent& Event) override;

    [[nodiscard]] Status BeginFrame() override;
    [[nodiscard]] Status BeginWindow(u16 Window) override;
    [[nodiscard]] Result<CommandBuffer> AllocateCommandBuffer(Windowing::WindowId Window, i32 Priority) override;
    [[nodiscard]] Status EndFrame() override;

    void GetRenderTargetFormats(Format* Color, Format* Depth) const override;
    [[nodiscard]] u32 GetCurrentFrame() const override {return CurrentFrame;}

    [[nodiscard]] Result<ShaderStageHandle> ShaderCreate(const eastl::string& File, const eastl::string& EntryPoint) override;
    void ShaderDestroy(ShaderStageHandle Shader) override;

    [[nodiscard]] Result<ShaderProgramHandle> ShaderProgramCreate(const ShaderProgramDesc& Desc) override;
    [[nodiscard]] Result<ShaderProgramHandle> ShaderProgramCreateFromFile(const eastl::string& File) override;
    void ShaderProgramDestroy(ShaderProgramHandle Program) override;

    [[nodiscard]] Result<ImageHandle> ImageCreate(Size2Du Size, Format Format, ImageUsageFlags Usage) override;
    [[nodiscard]] Result<ImageHandle> ImageCreate(Size3Du Size, Format Format, ImageUsageFlags Usage) override;
    void ImageDestroy(ImageHandle Image) override;
    void ImageUploadBatch(eastl::span<const ImageUploadDesc> Uploads, eastl::vector<Status>& Results) override;

    [[nodiscard]] Result<Shader::TextureAccessor> CreateAccessorData(ImageHandle Image, SamplerPreset Sampler) override;

    [[nodiscard]] Result<BufferHandle> BufferCreate(const BufferCreateParams& Params) override;
    [[nodiscard]] Status BufferResize(BufferHandle Buffer, u64 NewSize, bool CopyContents) override;
    void BufferDestroy(BufferHandle Buffer) override;

    [[nodiscard]] Status BufferWrite(const BufferHandle& Buffer, ConstByteView Data, u64 Offset) override;
    [[nodiscard]] Status BufferUpload(const BufferUploadDesc& Upload) override;
    [[nodiscard]] Status BufferIsReady(BufferHandle Handle) override;
    [[nodiscard]] Result<DeviceAddress> BufferGetDeviceAddress(BufferHandle Handle) override;

    // ==================================================================
    // VulkanCore methods
    // ==================================================================

    [[nodiscard]] vk::Instance GetInstance() const { return Instance; }
    [[nodiscard]] vk::PhysicalDevice GetPhysicalDevice() const { return PhysicalDevice; }
    [[nodiscard]] vk::Device GetDevice() const { return Device; }

    [[nodiscard]] u32 GetQueueFamily(const QueueRole Role) const { return QueueManager.GetFamily(Role); }
    [[nodiscard]] Result<u32> GetQueueFamily(const QueueRoleFlags Flags) const { return QueueManager.GetFirstFamily(Flags); }
    [[nodiscard]] VulkanQueue* GetQueue(const QueueRole Role) const { return QueueManager.Get(Role); };

    [[nodiscard]] VmaAllocator GetAllocator() const { return Allocator; }

    [[nodiscard]] const VulkanConfig& GetConfig() const {return Config;}
    [[nodiscard]] VulkanBindlessManager* GetBindlessManager() const {return BindlessManager.get();}
    [[nodiscard]] VulkanBufferManager* GetBufferManager() const {return BufferManager.get();}
    [[nodiscard]] VulkanShaderCache* GetShaderCache() const {return ShaderCache.get();}
    [[nodiscard]] VulkanTransferScheduler* GetTransferScheduler() const {return TransferScheduler.get();}

    [[nodiscard]] vk::CommandPool GetFrameCommandPool(const u32 Frame) const {return FrameDatas[Frame].CmdPool;}

private:

    struct FrameData {
        vk::CommandPool CmdPool{};
        vk::CommandBuffer TransferCommandBuffer{};
        vk::Fence InFlightFence{};
    };

private:
    vk::Instance Instance{nullptr};
    vk::DebugUtilsMessengerEXT DebugMessenger{nullptr};

    vk::PhysicalDevice PhysicalDevice{nullptr};
    vk::Device Device{nullptr};
    QueueManager QueueManager{};
    VmaAllocator Allocator{nullptr};
    VulkanConfig Config{};

    vk::PipelineCache PipelineCache{nullptr};

    eastl::array<FrameData, kMaxFramesInFlight> FrameDatas{};
    u32 CurrentFrame{0};
    eastl::vector<u16> FrameActiveSwapchains{};

    eastl::vector_map<u16, VulkanSwapchain> Swapchains{};

    eastl::unique_ptr<VulkanBindlessManager> BindlessManager{};
    eastl::unique_ptr<VulkanBufferManager> BufferManager{};

    eastl::unique_ptr<VulkanShaderCache> ShaderCache{};

    eastl::unique_ptr<VulkanTransferScheduler> TransferScheduler{};

    [[nodiscard]] bool InitInstance();
    [[nodiscard]] bool SelectPhysicalDevice();
    void SetBindlessLimits();
    [[nodiscard]] Status InitDevice(const eastl::vector<vk::DeviceQueueCreateInfo>& QueueCreateInfos);
    [[nodiscard]] bool InitAllocator();
    [[nodiscard]] bool InitPipelineCache();
    [[nodiscard]] bool InitFrameData();

    void Teardown();

    [[nodiscard]] eastl::vector<u8> LoadPipelineCacheData() const;
};
}
