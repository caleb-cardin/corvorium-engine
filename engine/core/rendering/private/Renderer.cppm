// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"

#include "EASTL/string.h"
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

Renderer::Renderer(RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const eastl::vector<eastl::string>& ShaderIncludePaths)
{
    CRVM_ASSERT(InEventHandler);

    EventHandler = InEventHandler;
    RenderCore = IRenderCore::Create(Api);

    RenderCreatedEvent Event{};
    RenderCreateParams Params{ShaderIncludePaths, Event};
    bool success = RenderCore->Initialize(Params);
    CRVM_ASSERT(success);

    EventHandler->Signal(Event);

    auto tag = EventHandler->Subscribe<Windowing::WindowOpenEvent>(
        [](const Windowing::WindowOpenEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnWindowOpened(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get()
        );
    UnsubEventList.emplace_back(eastl::move(tag));

    tag = EventHandler->Subscribe<Windowing::WindowFramebufferResizeEvent>(
        [](const Windowing::WindowFramebufferResizeEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnFramebufferResized(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get());
    UnsubEventList.emplace_back(eastl::move(tag));

    tag = EventHandler->Subscribe<Windowing::WindowCloseEvent>(
        [](const Windowing::WindowCloseEvent& Event, void* UserData)-> bool {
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
