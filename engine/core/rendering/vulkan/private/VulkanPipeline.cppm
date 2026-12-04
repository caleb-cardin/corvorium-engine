// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

module Rendering:VulkanPipelineImpl;
import vulkan;
import :VulkanPipeline;
import :VulkanPipelineUtils;
import :VulkanCore;

namespace Corvorium::Rendering::Vulkan {
ResultValue<VulkanPipeline> VulkanPipeline::CreateGraphics(const VulkanGraphicsPipelineCreateParams& Params)
{
    CRVM_ASSERT(Params.Core);
    CRVM_ASSERT(Params.ShaderCache);
    CRVM_ASSERT(Params.External.Module != ShaderHandle::kInvalidHandle);

    const VulkanShader* shader = Params.ShaderCache->GetShader(Params.External.Module);
    CRVM_ASSERT(shader);

    eastl::vector<GraphicsPipelineDescBuilder::ShaderStageInfo> StageInfos;
    StageInfos.reserve(shader->EntryPoints.size());

    for (const auto& entryPoint: shader->EntryPoints)
    {
        StageInfos.emplace_back(GraphicsPipelineDescBuilder::ShaderStageInfo{
            Util::ToVulkanType(entryPoint.Stage), entryPoint.Name.c_str()
        });
    }

    // TODO: Start here: hardcode something on any swapchain, add offscreen render target with fixed image format next commit

    //const Util::SurfaceInfo& surfaceInfo = Params.Core->GetSurfaceInfo();
    const vk::Format ColorAttachmentFormat = Params.Core->GetConfig().RenderTargetFormats.Color;
    vk::PipelineRenderingCreateInfo renderInfo;
    renderInfo.colorAttachmentCount = 1;
    renderInfo.pColorAttachmentFormats = &ColorAttachmentFormat;
    renderInfo.depthAttachmentFormat = renderInfo.stencilAttachmentFormat = Params.Core->GetConfig().RenderTargetFormats.DepthStencil;

    GraphicsPipelineDescBuilder builder{}; // builder needs to stay in scope
    builder.SetRenderingCreateInfo(&renderInfo)
            .AddMultiShader(shader->Module, StageInfos)
            .SetLayout(Params.Layout)
            .SetColorBlends(Params.External.ColorBlend, 1)
            .SetPrimitiveType(Params.External.Primitive)
            .SetDepthTestType(Params.External.DepthTest);

    ResultValue<vk::GraphicsPipelineCreateInfo> result = builder.Build();
    CRVM_LOG_RETURN_IF(!result.has_value(), ResultError(RenderResult::InvalidParameters), VulkanLogger, kError, "Failed to create pipeline");

    auto pipelineResult = Params.Core->GetDevice().createGraphicsPipeline(Params.PipelineCache, result.value());
    CRVM_LOG_RETURN_IF(!pipelineResult.has_value(),
                       ResultError(RenderResult::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create pipeline");

    return VulkanPipeline(PipelineType::Graphics, Params.Core, pipelineResult.value);
}


ResultValue<VulkanPipeline> VulkanPipeline::CreateCompute(const ComputePipelineCreateParams& Params)
{
    CRVM_ASSERT_MSG(false, "Vulkan compute pipeline creation not implemented");
    return ResultError(RenderResult::InternalError);
}


ResultValue<VulkanPipeline> VulkanPipeline::CreateRaytracing(const RaytracingPipelineCreateParams& Params)
{
    CRVM_ASSERT_MSG(false, "Vulkan raytracing pipeline creation not implemented");
    return ResultError(RenderResult::InternalError);
}

VulkanPipeline::~VulkanPipeline()
{
    if (Core && Pipeline) {Core->GetDevice().destroyPipeline(Pipeline);}
}

VulkanPipeline::VulkanPipeline(PipelineType InType, VulkanCore* InCore, vk::Pipeline InPipeline)
    : Handle{PipelineHandle::New()}
    , Type{InType}
    , Core{InCore}
    , Pipeline{InPipeline}
{}
}
