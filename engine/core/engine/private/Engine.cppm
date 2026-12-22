// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "EASTL/fixed_vector.h"
#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

module CorvoriumEngine:EngineImpl;
import :Engine;

import std;

namespace Corvorium {
eastl::unique_ptr<Engine> Engine::CreateInstance()
{
    if (InstanceCreated) return nullptr;

    Engine engine{};

    engine.EventBus = eastl::make_unique<Event::GlobalEventBus>();
    engine.InputSystem = eastl::make_unique<Input::InputSystem>();
    engine.WindowSystem = eastl::make_unique<Windowing::WindowSystem>();
    engine.FileSystem = eastl::make_unique<VFS::VirtualFileSystem>();

    engine.InputSystem->Initialize(engine.EventBus.get());
    engine.WindowSystem->Initialize(engine.InputSystem.get(), engine.EventBus.get());

    eastl::string physicalPath = (std::filesystem::current_path()
                                  / std::filesystem::path("resources")
                                  / std::filesystem::path("shaders")).string().c_str();
    engine.FileSystem->Mount(physicalPath, "shaders");
    physicalPath = (std::filesystem::current_path()
                    / std::filesystem::path("resources")
                    / std::filesystem::path("images")).string().c_str();
    engine.FileSystem->Mount(physicalPath, "images");
    physicalPath = (std::filesystem::current_path()
                    / std::filesystem::path("resources")
                    / std::filesystem::path("models")).string().c_str();
    engine.FileSystem->Mount(physicalPath, "models");

    eastl::vector<eastl::string> shaderPaths{};
    shaderPaths.reserve(2);
    auto resolved = engine.FileSystem->ResolveVirtualPath("shaders://");
    CRVM_ASSERT(resolved.has_value());
    shaderPaths.emplace_back(eastl::move(resolved.value()));

    resolved = engine.FileSystem->ResolveVirtualPath("shaders://include/");
    CRVM_ASSERT(resolved.has_value());
    shaderPaths.emplace_back(eastl::move(resolved.value()));

    resolved = engine.FileSystem->ResolveVirtualPath("shaders://modules/");
    CRVM_ASSERT(resolved.has_value());
    shaderPaths.emplace_back(eastl::move(resolved.value()));

    engine.Renderer = eastl::make_unique<Rendering::Renderer>();
    engine.Renderer->Initialize(Rendering::RenderingAPI::Vulkan, engine.EventBus.get(), shaderPaths);

    InstanceCreated = true;
    return eastl::make_unique<Engine>(eastl::move(engine));
}

Engine::~Engine()
{
    InstanceCreated = false;
}

void Engine::PostInit()
{
    Timer.Start();
}

void Engine::Tick(Client& TickClient)
{
    const f32 dt = Timer.Tick();
    WindowSystem->PollEvents();
    InputSystem->PollInput();

    TickClient.Update(dt);

    if (Renderer->GetCore()->BeginFrame() == Rendering::RenderResult::Success)
    {
        BeginWindows();

        TickClient.Render();

        auto res = Renderer->GetCore()->EndFrame();
        CRVM_ASSERT(res == Rendering::RenderResult::Success);
    }
}

VFS::VirtualFileSystem& Engine::VFS() const
{
    CRVM_ASSERT(FileSystem);
    return *FileSystem.get();
}

Event::GlobalEventBus& Engine::Events() const
{
    CRVM_ASSERT(EventBus);
    return *EventBus.get();
}

Input::InputSystem& Engine::Input() const
{
    CRVM_ASSERT(InputSystem);
    return *InputSystem.get();
}

Windowing::WindowSystem& Engine::Windows() const
{
    CRVM_ASSERT(WindowSystem);
    return *WindowSystem.get();
}

Rendering::Renderer& Engine::Render() const
{
    CRVM_ASSERT(Renderer);
    return *Renderer.get();
}

Engine::Engine() = default;

void Engine::BeginWindows()
{
    ActiveWindows.clear();
    Windowing::WindowVector windows{};
    WindowSystem->GetAllWindows(windows);

    for (const auto id: windows)
    {
        const auto res = Renderer->GetCore()->BeginWindow(id);
        if (res == Rendering::RenderResult::Success) ActiveWindows.emplace_back(id);
    }
}
}
