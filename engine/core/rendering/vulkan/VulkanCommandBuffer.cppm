// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "shaders/SharedDef.h"

module Rendering:VulkanCommandBuffer;
import vulkan;
import :VulkanCore;
import :VulkanBindlessManager;
import :VulkanSwapchain;
import :Types;
import Primitives;

namespace Corvorium::Rendering::Vulkan {

class VulkanCommandBuffer {
public:
    VulkanCommandBuffer() = delete;

    VulkanCommandBuffer(VulkanCore* InCore, VulkanSwapchain* InSwapchain, vk::CommandBuffer Cb)
        : Core{InCore}
        , Swapchain{InSwapchain}
        , CmdBuf{Cb}
    {
        CRVM_ASSERT(Core);
        CRVM_ASSERT(Swapchain);

        CachedLayout = Core->GetBindlessManager()->GetPipelineLayout();
    }

    ~VulkanCommandBuffer() = default;

    VulkanCommandBuffer(const VulkanCommandBuffer&) = delete;
    VulkanCommandBuffer(VulkanCommandBuffer&&) = default;
    VulkanCommandBuffer& operator=(const VulkanCommandBuffer&) = delete;
    VulkanCommandBuffer& operator=(VulkanCommandBuffer&&) = default;

    [[nodiscard]] bool Begin() const
    {
        const vk::CommandBufferBeginInfo info{};
        const vk::Result res = CmdBuf.begin(info);
        CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kError, "Failed to begin command recording");

        auto* bindlessMngr = Core->GetBindlessManager();
        vk::DescriptorSet ds = bindlessMngr->GetDescriptorSet();
        vk::BindDescriptorSetsInfo bindInfo;
        bindInfo.stageFlags = vk::ShaderStageFlagBits::eAll;
        bindInfo.firstSet = 0;
        bindInfo.descriptorSetCount = 1;
        bindInfo.pDescriptorSets = &ds;
        bindInfo.layout = bindlessMngr->GetPipelineLayout();
        CmdBuf.bindDescriptorSets2(bindInfo);
        return true;
    }

    void BeginRendering(const RenderBeginOp BeginOp) const
    {
        vk::RenderingAttachmentInfo colorAttachment;
        vk::RenderingAttachmentInfo depthAttachment;
        vk::RenderingInfo renderInfo;
        Swapchain->FillRenderingInfo(colorAttachment, depthAttachment, renderInfo, BeginOp);

        CmdBuf.beginRendering(renderInfo);
    }

    void BindGraphicsPipeline(PipelineHandle Pipeline) const
    {
        const VulkanPipeline* PipelineToBind = Core->FindPipeline(Pipeline);
        CRVM_LOG_RETURN_IF(PipelineToBind == nullptr, /*void*/;, VulkanLogger, kError, "Failed to bind pipeline: Pipeline not found.");

        CmdBuf.bindPipeline(vk::PipelineBindPoint::eGraphics, PipelineToBind->Get());

        const vk::Extent2D scExtent = Swapchain->GetExtent();
        vk::Viewport viewport;
        viewport.x = 0;
        viewport.y = 0;
        viewport.width = static_cast<f32>(scExtent.width);
        viewport.height = static_cast<f32>(scExtent.height);
        viewport.minDepth = 0.f;
        viewport.maxDepth = 1.f;

        CmdBuf.setViewport(0, 1, &viewport);

        vk::Rect2D scissor;
        scissor.offset = vk::Offset2D{0, 0};
        scissor.extent = scExtent;

        CmdBuf.setScissor(0, 1, &scissor);
    }

    void BindIndexBuffer(const BufferHandle IndexBuffer, const IndexBufferType Type) const
    {
        auto* bufferMngr = Core->GetBufferManager();
        const auto res = bufferMngr->FindBuffer(IndexBuffer, Core->GetCurrentFrame());
        CRVM_LOG_RETURN_IF(!res.has_value(), /*void*/;, VulkanLogger, kError, "Failed to bind index buffer: resource not found");

        const vk::Buffer buffer = res.value()->GetBuffer();
        CmdBuf.bindIndexBuffer(buffer, 0, Util::ToVulkanType(Type));
    }

    void PushDrawData(const Shader::GPUPtr<void> Ptr) const
    {
        Shader::PushData pc{};
        pc.pDraw = Ptr;

        CmdBuf.pushConstants(CachedLayout, vk::ShaderStageFlagBits::eAll, 0, sizeof(Shader::PushData), &pc);
    }

    void ResetScissor() const
    {
        vk::Rect2D scissor;
        scissor.offset = vk::Offset2D{0, 0};
        scissor.extent = Swapchain->GetExtent();

        CmdBuf.setScissor(0, 1, &scissor);
    }

    void SetScissor(const Rect2D Scissor) const
    {
        vk::Rect2D scissor;
        scissor.offset = vk::Offset2D{Scissor.Offset.X, Scissor.Offset.Y};
        scissor.extent = vk::Extent2D{Scissor.Size.X, Scissor.Size.Y};

        CmdBuf.setScissor(0, 1, &scissor);
    }

    void Draw(const u32 Count) const
    {
        CmdBuf.draw(Count, 1, 0, 0);
    }

    void DrawIndexed(const u32 Count, const u32 First) const
    {
        CmdBuf.drawIndexed(Count, 1, First, 0, 0);
    }

    void EndRendering() const
    {
        CmdBuf.endRendering();
    }

    [[nodiscard]] bool End() const
    {
        const vk::Result res = CmdBuf.end();
        CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kError, "Failed to begin command recording");
        return true;
    }

private:
    VulkanCore* Core{nullptr};
    VulkanSwapchain* Swapchain{nullptr};
    vk::CommandBuffer CmdBuf{nullptr};
    vk::PipelineLayout CachedLayout{nullptr};
};
}
