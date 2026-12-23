// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/optional.h"

#include "shaders/SharedDef.hpp"

module Rendering:VulkanCommandBuffer;
import vulkan;
import :VulkanCore;
import :VulkanBindlessManager;
import :VulkanSwapchain;
import :Types;
import :RenderTarget;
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
        constexpr vk::CommandBufferBeginInfo info{};
        const vk::Result res = CmdBuf.begin(info);
        CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kError, "Failed to begin command recording");

        const auto* bindlessMngr = Core->GetBindlessManager();
        const vk::DescriptorSet ds = bindlessMngr->GetDescriptorSet();
        vk::BindDescriptorSetsInfo bindInfo;
        bindInfo.stageFlags = vk::ShaderStageFlagBits::eAll;
        bindInfo.firstSet = 0;
        bindInfo.descriptorSetCount = 1;
        bindInfo.pDescriptorSets = &ds;
        bindInfo.layout = bindlessMngr->GetPipelineLayout();
        CmdBuf.bindDescriptorSets2(bindInfo);

        SetupInitialRenderState();

        return true;
    }

    void BeginRendering(const RenderBeginOp BeginOp) const
    {
        vk::ImageView color, depth;
        Swapchain->GetAttachmentViews(color, depth);
        BeginRendering_Internal(BeginOp, Swapchain->GetExtent(), color, depth);
    }

    void BeginRendering(const RenderTarget& Target, const RenderBeginOp BeginOp)
    {
        RenderExtent.emplace(Util::ToVulkanExtent(Target.GetSize()));

        auto* bindlessMngr = Core->GetBindlessManager();
        const auto* color = bindlessMngr->GetImage(Target.GetColorImage());
        const auto* depth = bindlessMngr->GetImage(Target.GetDepthImage());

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
        colorBarrier.image = color->GetImage();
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
        depthBarrier.image = depth->GetImage();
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

        CmdBuf.pipelineBarrier2(beginDep);

        BeginRendering_Internal(BeginOp, RenderExtent.value(), color->GetImageView(), depth->GetImageView());
    }

    void SetRenderState(const RenderState& NewState)
    {
        const bool force = !CurrentState.has_value();
        if (force || CurrentState.value().Primitive != NewState.Primitive)
            CmdBuf.setPrimitiveTopology(Util::ToVulkanType(NewState.Primitive));

        if (force || CurrentState.value().DepthTest != NewState.DepthTest)
            UpdateDepth(NewState.DepthTest);

        if (force || CurrentState.value().ColorBlend != NewState.ColorBlend)
            UpdateColorBlend(NewState.ColorBlend);

        if (force || CurrentState.value().Cull != NewState.Cull)
            CmdBuf.setCullMode(Util::ToVulkanType(NewState.Cull));

        if (force || CurrentState.value().Fill != NewState.Fill)
            CmdBuf.setPolygonModeEXT(Util::ToVulkanType(NewState.Fill));

        CurrentState = NewState;
    }

    void BindShaderProgram(const ShaderProgramHandle Program) const
    {
        const auto* shaderCache = Core->GetShaderCache();

        auto stages = shaderCache->GetShaderProgramStages(Program);

        CmdBuf.bindShadersEXT(static_cast<u32>(stages.Stages.size()), stages.Stages.data(), stages.Shaders.data());

        const vk::Extent2D extent = GetActiveExtent();
        vk::Viewport viewport{};
        viewport.x = 0;
        viewport.y = 0;
        viewport.width = static_cast<f32>(extent.width);
        viewport.height = static_cast<f32>(extent.height);
        viewport.minDepth = 0.f;
        viewport.maxDepth = 1.f;

        CmdBuf.setViewportWithCount(1, &viewport);

        vk::Rect2D scissor;
        scissor.offset = vk::Offset2D{0, 0};
        scissor.extent = extent;

        CmdBuf.setScissorWithCount(1, &scissor);
    }

    void BindIndexBuffer(const BufferHandle IndexBuffer, const IndexBufferType Type) const
    {
        auto* bufferMngr = Core->GetBufferManager();
        const auto res = bufferMngr->FindBuffer(IndexBuffer, Core->GetCurrentFrame());
        CRVM_LOG_RETURN_IF(!res.has_value(), /*void*/;, VulkanLogger, kError, "Failed to bind index buffer: resource not found");

        const vk::Buffer buffer = res.value()->GetBuffer();
        CmdBuf.bindIndexBuffer(buffer, 0, Util::ToVulkanType(Type));
    }

    void PushData(Shader::GPUPtr<Shader::FrameData> Frame, Shader::GPUPtr<void> Draw) const
    {
        Shader::PushData pc{};
        pc.pFrame = Frame;
        pc.pDraw = Draw;

        CmdBuf.pushConstants(CachedLayout, vk::ShaderStageFlagBits::eAll, 0, sizeof(Shader::PushData), &pc);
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
        scissor.extent = GetActiveExtent();

        CmdBuf.setScissorWithCount(1, &scissor);
    }

    void SetScissor(const Rect2D Scissor) const
    {
        vk::Rect2D scissor;
        scissor.offset = vk::Offset2D{Scissor.Offset.X, Scissor.Offset.Y};
        scissor.extent = vk::Extent2D{Scissor.Size.X, Scissor.Size.Y};

        CmdBuf.setScissorWithCount(1, &scissor);
    }

    void Draw(const u32 Count) const
    {
        CRVM_ASSERT(CurrentState.has_value());
        CmdBuf.draw(Count, 1, 0, 0);
    }

    void DrawIndexed(const u32 Count, const u32 First) const
    {
        CRVM_ASSERT(CurrentState.has_value());
        CmdBuf.drawIndexed(Count, 1, First, 0, 0);
    }

    void EndRendering() const
    {
        CmdBuf.endRendering();
    }

    void EndRendering(const RenderTarget& Target)
    {
        CmdBuf.endRendering();

        auto* bindlessMngr = Core->GetBindlessManager();
        const auto* color = bindlessMngr->GetImage(Target.GetColorImage());
        vk::ImageMemoryBarrier2 colorBarrier{};
        colorBarrier.srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput;
        colorBarrier.srcAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
        colorBarrier.dstStageMask = vk::PipelineStageFlagBits2::eFragmentShader;
        colorBarrier.dstAccessMask = vk::AccessFlagBits2::eShaderSampledRead;
        colorBarrier.oldLayout = vk::ImageLayout::eColorAttachmentOptimal;
        colorBarrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
        colorBarrier.srcQueueFamilyIndex = vk::QueueFamilyIgnored;
        colorBarrier.dstQueueFamilyIndex = vk::QueueFamilyIgnored;
        colorBarrier.image = color->GetImage();
        colorBarrier.subresourceRange = vk::ImageSubresourceRange{
            vk::ImageAspectFlagBits::eColor,
            0u,
            1u,
            0u,
            1u
        };

        vk::DependencyInfo beginDep;
        beginDep.imageMemoryBarrierCount = 1;
        beginDep.pImageMemoryBarriers = &colorBarrier;

        CmdBuf.pipelineBarrier2(beginDep);

        RenderExtent.reset();
    }

    [[nodiscard]] bool End()
    {
        CurrentState.reset();
        const vk::Result res = CmdBuf.end();
        CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kError, "Failed to begin command recording");
        return true;
    }

private:
    VulkanCore* Core{nullptr};
    VulkanSwapchain* Swapchain{nullptr};
    vk::CommandBuffer CmdBuf{nullptr};
    vk::PipelineLayout CachedLayout{nullptr};
    eastl::optional<vk::Extent2D> RenderExtent{};
    eastl::optional<RenderState> CurrentState{};

    // TODO : Multi-color attachment support

    [[nodiscard]] vk::Extent2D GetActiveExtent() const
    {
        return RenderExtent.has_value() ? RenderExtent.value() : Swapchain->GetExtent();
    }

    void SetupInitialRenderState() const
    {
        CmdBuf.setVertexInputEXT(0, nullptr, 0, nullptr);
        // CmdBuf.setTessellationDomainOriginEXT(...)
        CmdBuf.setPrimitiveRestartEnable(false);
        CmdBuf.setRasterizerDiscardEnable(false);
        CmdBuf.setRasterizationSamplesEXT(vk::SampleCountFlagBits::e1);
        CmdBuf.setFrontFace(vk::FrontFace::eCounterClockwise);
        CmdBuf.setDepthBiasEnable(false);
        CmdBuf.setLineWidth(1.f);
        constexpr vk::SampleMask mask = 0xFFFFFFFF;
        CmdBuf.setSampleMaskEXT(vk::SampleCountFlagBits::e1, &mask);
        CmdBuf.setAlphaToCoverageEnableEXT(false);
        CmdBuf.setStencilTestEnable(false);
        constexpr f32 blendConstants[4] = {1.f, 1.f, 1.f, 1.f};
        CmdBuf.setBlendConstants(blendConstants);
        // TODO: Multi-color attachments
        constexpr vk::ColorComponentFlags colorWriteMask = vk::FlagTraits<vk::ColorComponentFlagBits>::allFlags;
        CmdBuf.setColorWriteMaskEXT(0, 1, &colorWriteMask);
    }

    void UpdateDepth(const DepthTestType NewDepth) const
    {
        switch (NewDepth)
        {
        case DepthTestType::Disabled:
        {
            CmdBuf.setDepthTestEnable(false);
            break;
        }
        case DepthTestType::Opaque:
        {
            CmdBuf.setDepthTestEnable(true);
            CmdBuf.setDepthWriteEnable(true);
            CmdBuf.setDepthCompareOp(vk::CompareOp::eLess);
            break;
        }
        case DepthTestType::Transparent:
        {
            CmdBuf.setDepthTestEnable(true);
            CmdBuf.setDepthWriteEnable(false);
            CmdBuf.setDepthCompareOp(vk::CompareOp::eLess);
            break;
        }
        default:
            CRVM_ASSERT_MSG(false, "Unhandled DepthTest type");
            break;
        }
    }

    void UpdateColorBlend(const ColorBlendType Blend)
    {
        // TODO: Multi-color attachments
        constexpr vk::Bool32 blendEnable{true};
        constexpr vk::Bool32 blendDisable{false};
        switch (Blend) {
        case ColorBlendType::None:
        {
            CmdBuf.setColorBlendEnableEXT(0, 1, &blendDisable);
            break;
        }
        case ColorBlendType::Alpha:
        {
            static constexpr vk::ColorBlendEquationEXT kBlendEq{
                vk::BlendFactor::eSrcAlpha,
                vk::BlendFactor::eOneMinusSrcAlpha,
                vk::BlendOp::eAdd,
                vk::BlendFactor::eOne,
                vk::BlendFactor::eOneMinusSrcAlpha,
                vk::BlendOp::eAdd
            };
            CmdBuf.setColorBlendEnableEXT(0, 1, &blendEnable);
            CmdBuf.setColorBlendEquationEXT(0, 1, &kBlendEq);
            break;
        }
        case ColorBlendType::Additive:
        {
            static constexpr vk::ColorBlendEquationEXT kBlendEq{
                vk::BlendFactor::eSrcAlpha,
                vk::BlendFactor::eOne,
                vk::BlendOp::eAdd,
                vk::BlendFactor::eOne,
                vk::BlendFactor::eOne,
                vk::BlendOp::eAdd
            };
            CmdBuf.setColorBlendEnableEXT(0, 1, &blendEnable);
            CmdBuf.setColorBlendEquationEXT(0, 1, &kBlendEq);
            break;
        }
        default:
            CRVM_ASSERT_MSG(false, "Unhandled ColorBlend type");
            break;
        }

    }

    void BeginRendering_Internal(const RenderBeginOp BeginOp,
                                 const vk::Extent2D Extent,
                                 const vk::ImageView ColorView,
                                 const vk::ImageView DepthView) const
    {
        vk::RenderingAttachmentInfo colorAttachment;
        colorAttachment.imageView = ColorView;
        colorAttachment.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
        // TODO : MSAA
        colorAttachment.loadOp = BeginOp == RenderBeginOp::Clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
        colorAttachment.storeOp = vk::AttachmentStoreOp::eStore;
        colorAttachment.clearValue = vk::ClearColorValue{0.f, 0.f, 0.f, 1.f};

        vk::RenderingAttachmentInfo depthAttachment;
        depthAttachment.imageView = DepthView;
        depthAttachment.imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
        depthAttachment.loadOp = BeginOp == RenderBeginOp::Clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
        depthAttachment.storeOp = vk::AttachmentStoreOp::eStore;
        depthAttachment.clearValue = vk::ClearDepthStencilValue{1.f, 0};

        vk::RenderingInfo renderInfo;
        renderInfo.renderArea = vk::Rect2D{{0, 0}, Extent};
        renderInfo.layerCount = 1;
        renderInfo.colorAttachmentCount = 1;
        renderInfo.pColorAttachments = &colorAttachment;
        renderInfo.pDepthAttachment = DepthView ? &depthAttachment : nullptr;

        CmdBuf.beginRendering(renderInfo);
    }
};
}
