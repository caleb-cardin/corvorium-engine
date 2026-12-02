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

Renderer::Renderer(RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const RenderCreateParams& Params)
{
    CRVM_ASSERT(InEventHandler);

    EventHandler = InEventHandler;
    RenderCore = IRenderCore::Create(Api);
    bool success = RenderCore->Initialize(Params);
    CRVM_ASSERT(success);

    auto tag = EventHandler->Subscribe<OS::WindowFramebufferResizeEvent>(
        [](const OS::WindowFramebufferResizeEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnFramebufferResized(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get());
    UnsubEventList.emplace_back(eastl::move(tag));

    tag = EventHandler->Subscribe<OS::WindowCloseEvent>(
        [](const OS::WindowCloseEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnWindowClosed(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get());
    UnsubEventList.emplace_back(eastl::move(tag));
}

Renderer::~Renderer()
{
    for (const auto& tag : UnsubEventList)
    {
        EventHandler->Unsubscribe(tag);
    }
    UnsubEventList.clear();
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
