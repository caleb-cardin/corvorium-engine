// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/sort.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

module Rendering:VulkanSwapchain;
import vulkan;
import :VulkanImage;
import :VulkanQueue;
import :VulkanUtils;
import :Types;
import std;

namespace Corvorium::Rendering::Vulkan {
class VulkanCore;

struct SwapchainInfo {
    vk::SurfaceFormatKHR ColorFormat;
    vk::PresentModeKHR PresentMode;
};

struct VulkanSwapchainCreateParams {
    vk::Instance Instance;
    VulkanCore* Core;
    vk::SurfaceKHR Surface;
    u32 GraphicsQueue;
    u32 PresentQueue;
};

struct VulkanSwapchainSubmitInfo {
    vk::SemaphoreSubmitInfo WaitSemaphoreInfo;
    vk::SemaphoreSubmitInfo SignalSemaphoreInfo;
    eastl::vector<vk::CommandBufferSubmitInfo> CommandBuffersInfo;

    vk::SubmitInfo2 GetSubmit() const
    {
        vk::SubmitInfo2 submitInfo{};
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &WaitSemaphoreInfo;
        submitInfo.commandBufferInfoCount = static_cast<u32>(CommandBuffersInfo.size());
        submitInfo.pCommandBufferInfos = CommandBuffersInfo.data();
        submitInfo.signalSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &SignalSemaphoreInfo;
        return submitInfo;
    }
};

class VulkanSwapchain {
    struct FrameCommandList {
        struct OrderedBuffer {
            i32 Priority{0};
            vk::CommandBuffer Cb{nullptr};
        };

        eastl::vector<OrderedBuffer> CommandBuffers{};

        void Sort()
        {
            eastl::sort(CommandBuffers.begin(),
                        CommandBuffers.end(),
                        [](const OrderedBuffer& A, const OrderedBuffer& B) -> bool {
                            return A.Priority < B.Priority;
                        });
        }
    };

public:
    inline static constexpr i32 kOrderPriorityMax = std::numeric_limits<i32>::min();
    inline static constexpr i32 kOrderPriorityMin = std::numeric_limits<i32>::max();

    static ResultValue<VulkanSwapchain> Create(const VulkanSwapchainCreateParams& Params);

    VulkanSwapchain(const VulkanSwapchain&) = delete;
    VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

    VulkanSwapchain(VulkanSwapchain&& Other) noexcept = default;
    VulkanSwapchain& operator=(VulkanSwapchain&& Other) noexcept = default;

    ~VulkanSwapchain();

    [[nodiscard]] bool IsInitialized() const { return Initialized; }
    void Teardown();

    [[nodiscard]] vk::SwapchainKHR GetSwapchain() const { return Swapchain; }
    [[nodiscard]] vk::SurfaceKHR GetSurface() const { return Surface; }
    [[nodiscard]] vk::Image GetFramebufferImage(u32 Index) const { return FramebufferImages[Index]; }
    [[nodiscard]] vk::ImageView GetFramebufferImageView(u32 Index) const { return FramebufferImageViews[Index]; }

    [[nodiscard]] vk::Image GetColorImage(const u32 Frame) const { return ColorImages[Frame] ? ColorImages[Frame]->GetImage() : nullptr; }
    [[nodiscard]] vk::Image GetDepthImage(const u32 Frame) const { return DepthImages[Frame] ? DepthImages[Frame]->GetImage() : nullptr; }

    [[nodiscard]] vk::ImageView GetDepthImageView(const u32 Frame) const
    {
        return DepthImages[Frame] ? DepthImages[Frame]->GetImageView() : nullptr;
    }

    [[nodiscard]] vk::Extent2D GetExtent() const { return CurrentExtent; }
    [[nodiscard]] bool IsOutOfDate() const { return bIsOutOfDate; }
    [[nodiscard]] bool IsMinimized() const { return bIsMinimized; }

    [[nodiscard]] RenderResult CreateOrRecreateSwapchain();
    void OnWindowResized(u32 Width, u32 Height);

    [[nodiscard]] vk::Result AcquireImage(u32 Frame);

    [[nodiscard]] vk::Result AllocateCommandBuffer(u32 Frame, i32 Priority, vk::CommandBuffer& OutCmdBuf);

    [[nodiscard]] VulkanSwapchainSubmitInfo CollectSubmitInfo(u32 Frame);
    void GetPresentInfo(vk::SwapchainKHR& OutSwapchain, vk::Semaphore& OutFrameCompleteSemaphore, u32& OutImageIndex) const;
    void HandlePresentResult(vk::Result Result);

    void FillRenderingInfo(vk::RenderingAttachmentInfo& ColorAttachment,
                           vk::RenderingAttachmentInfo& DepthAttachment,
                           vk::RenderingInfo& RenderInfo,
                           RenderBeginOp BeginOp) const;

private:
    Auto<VulkanCore*> Core{nullptr};

    Auto<vk::SwapchainKHR> Swapchain{nullptr};
    Auto<vk::SurfaceKHR> Surface{nullptr};
    SwapchainInfo FormatMode{};
    eastl::vector<vk::Image> FramebufferImages{};
    eastl::vector<vk::ImageView> FramebufferImageViews{};

    eastl::array<eastl::unique_ptr<VulkanImage>, kMaxFramesInFlight> ColorImages{};
    eastl::array<eastl::unique_ptr<VulkanImage>, kMaxFramesInFlight> DepthImages{};

    u32 LastAcquiredImage{~0x0u};
    vk::Extent2D CurrentExtent{};

    eastl::array<FrameCommandList, kMaxFramesInFlight> FrameCommandLists{};
    eastl::array<vk::Semaphore, kMaxFramesInFlight> ImageAvailableSemaphores{nullptr, nullptr};
    eastl::vector<vk::Semaphore> FrameCompleteSemaphores{};

    bool Initialized{false};
    bool bIsOutOfDate{false};
    bool bIsMinimized{false};

    VulkanSwapchain() = default;

    bool CreateSyncPrimitives();
    void RecreateFrameCompleteSema(u32 NewCount);
    void ReleaseCommandResources();
    bool SelectSurfaceFormats();
    [[nodiscard]] vk::Result InitializeCommandList(u32 Frame);
    void FreeCommandBuffers(u32 Frame);

    vk::Result AllocateCommandBuffer_Internal(const u32 Frame, const i32 Priority, vk::CommandBuffer& OutCmdBuf);
};
}
