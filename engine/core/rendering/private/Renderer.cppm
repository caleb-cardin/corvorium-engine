// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"

module Rendering:RendererImpl;
import :Renderer;
import :RenderCore;
import :VulkanCore;

namespace Corvorium::Rendering {
CRVM_API Log::Logger RenderLogger {"Rendering"};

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

void Renderer::Initialize(const RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const eastl::vector<eastl::string>& ShaderIncludePaths)
{
    CRVM_ASSERT(InEventHandler);

    EventHandler = InEventHandler;
    RenderCore = IRenderCore::Create(Api);

    RenderCreatedEvent createdEvent{};
    RenderCreateParams Params{ShaderIncludePaths, createdEvent};
    bool success = RenderCore->Initialize(Params);
    CRVM_ASSERT(success);

    EventHandler->Signal(createdEvent);

    EventHandler->Subscribe<Windowing::WindowOpenEvent>(
        [](const Windowing::WindowOpenEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnWindowOpened(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get()
    );

    EventHandler->Subscribe<Windowing::WindowFramebufferResizeEvent>(
        [](const Windowing::WindowFramebufferResizeEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnFramebufferResized(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get());

    EventHandler->Subscribe<Windowing::WindowCloseEvent>(
        [](const Windowing::WindowCloseEvent& Event, void* UserData)-> bool {
            return static_cast<IRenderCore*>(UserData)->OnWindowClosed(Event);
        },
        Event::GlobalEventCategory::First,
        RenderCore.get());
}

RenderTarget Renderer::CreateRenderTarget(const Size2Du Size) const
{
    CRVM_ASSERT(RenderCore);

    RenderTarget newTarget{};
    newTarget.Core = RenderCore.get();
    newTarget.Size = Size;

    if (Size != Size2Du{0, 0}) newTarget.CreateOrRecreate();

    return newTarget;
}

}
