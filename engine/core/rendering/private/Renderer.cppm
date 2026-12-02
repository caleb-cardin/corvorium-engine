// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "EASTL/unique_ptr.h"

module Rendering:RendererImpl;
import :Renderer;
import :RenderCore;
import :VulkanCore;

namespace Corvorium::Rendering {

eastl::unique_ptr<IRenderCore> IRenderCore::Create(RenderingAPI Api)
{
    switch (Api)
    {
    case RenderingAPI::Auto:
        break;
    case RenderingAPI::Vulkan:
        return eastl::make_unique<Vulkan::VulkanCore>();
    case RenderingAPI::DX12:
        break;
    }
    return nullptr;
}

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

bool Renderer::Initialize(RenderingAPI Api, const RenderCreateParams& Params)
{
    gRenderer = eastl::make_unique<Renderer>();
    gRenderer->RenderCore = IRenderCore::Create(Api);
    return gRenderer->RenderCore->Initialize(Params);
}
template<BufferType Type>
Buffer<Type> Renderer::NewBuffer(const BufferCreateParams& Params)
{
    CRVM_ASSERT(RenderCore);
    return {};
}

template<typename T, BufferType Type>
GPUArray<T, Type> Renderer::NewArray(const BufferCreateParams& Params)
{
    CRVM_ASSERT(RenderCore);
    return {};
}
}
