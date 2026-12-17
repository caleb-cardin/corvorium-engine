// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

#include "common/Logging.hpp"
export module Application;
import Logging;
import Event;
import IO;
import Windowing;
import Input;
import Rendering;
import VFS;
import UI;

import std;

export namespace Corvorium {
class CRVM_API Application {
public:
    explicit Application(eastl::string&& AppName);
    virtual ~Application();

    [[nodiscard]] bool IsInitialized() const;

    void Run();

protected:
    virtual void SomethingElse() = 0;

private:
    eastl::string Name;
    Log::Logger AppLogger;
    eastl::unique_ptr<Event::GlobalEventBus> EventBus{nullptr};
    eastl::unique_ptr<Input::InputSystem> InputSystem{nullptr};
    eastl::unique_ptr<Windowing::WindowSystem> WindowSystem{nullptr};
    eastl::unique_ptr<VFS::VirtualFileSystem> FileSystem{nullptr};
    eastl::unique_ptr<Rendering::Renderer> Renderer{nullptr};

    eastl::unique_ptr<UI::UISystem> UISystem{nullptr};

    bool Initialized{false};

    Windowing::WindowId MainWindow{};
};

Application::Application(eastl::string&& AppName)
    : Name{eastl::move(AppName)}
    , AppLogger{Name}
    , EventBus{eastl::make_unique<Event::GlobalEventBus>()}
    , InputSystem{eastl::make_unique<Input::InputSystem>()}
    , WindowSystem{eastl::make_unique<Windowing::WindowSystem>()}
    , FileSystem{eastl::make_unique<VFS::VirtualFileSystem>()}
{
    InputSystem->Initialize(EventBus.get());
    WindowSystem->Initialize(InputSystem.get(), EventBus.get());

    eastl::string physicalPath = (std::filesystem::current_path()
                                  / std::filesystem::path("resources")
                                  / std::filesystem::path("shaders")).string().c_str();
    FileSystem->Mount(physicalPath, "shaders");
    physicalPath = (std::filesystem::current_path()
                    / std::filesystem::path("resources")
                    / std::filesystem::path("images")).string().c_str();
    FileSystem->Mount(physicalPath, "images");

    eastl::vector<eastl::string> shaderPaths{};
    shaderPaths.reserve(2);
    auto resolved = FileSystem->ResolveVirtualPath("shaders://");
    CRVM_ASSERT(resolved.has_value());
    shaderPaths.emplace_back(eastl::move(resolved.value()));

    resolved = FileSystem->ResolveVirtualPath("shaders://include/");
    CRVM_ASSERT(resolved.has_value());
    shaderPaths.emplace_back(eastl::move(resolved.value()));

    Renderer = eastl::make_unique<Rendering::Renderer>(Rendering::RenderingAPI::Vulkan, EventBus.get(), shaderPaths);

    auto optWindow = WindowSystem->NewWindow(1600, 900, Name.c_str());
    if (!optWindow.has_value())
    {
        return;
    }
    MainWindow = optWindow.value();

    UISystem = eastl::make_unique<UI::UISystem>(EventBus.get(), WindowSystem.get(), Renderer.get());
    UISystem->InitializeWindow(MainWindow);

    Initialized = true;
}

Application::~Application() = default;

bool Application::IsInitialized() const
{
    return Initialized;
}

void Application::Run()
{
    using ClockT = std::chrono::steady_clock;
    auto lastTime = ClockT::now();
    Rendering::IRenderCore* renderCore = Renderer->GetCore();

    auto shaderPathRes = FileSystem->ResolveVirtualPath("shaders://Test.slang");;
    if (!shaderPathRes.has_value()) return;
    auto shaderRes = renderCore->ShaderCreate(shaderPathRes.value());
    if (!shaderRes.has_value()) return;
    Rendering::ShaderHandle testShader = shaderRes.value();

    Rendering::GraphicsPipelineCreateParams params{};
    params.Module = testShader;
    params.Primitive = Rendering::PrimitiveType::TriangleList;
    params.DepthTest = Rendering::DepthTestType::Default;
    params.ColorBlend = Rendering::ColorBlendType::Alpha;

    auto pipelineRes = renderCore->PipelineCreate(params);
    if (!pipelineRes.has_value()) return;
    Rendering::PipelineHandle testPipeline = pipelineRes.value();

    while (!WindowSystem->IsWindowClosed(MainWindow))
    {
        auto currentTime = ClockT::now();
        std::chrono::duration<f32> elapsed = currentTime - lastTime;
        lastTime = currentTime;

        WindowSystem->PollEvents();
        InputSystem->Update();



        if (renderCore->BeginFrame() == Rendering::RenderResult::Success)
        {
            if (WindowSystem->IsWindowClosed(MainWindow))
            {
                auto res = renderCore->EndFrame();
                break;
            }

            if (renderCore->BeginWindow(MainWindow) != Rendering::RenderResult::Success)
            {
                auto res = renderCore->EndFrame();
                continue;
            }

            InputSystem->Deliver(UISystem.get());
            UISystem->NewFrame(elapsed.count());
            InputSystem->Commit(UISystem.get());

            UISystem->Draw();

            auto cbRes = renderCore->AllocateCommandBuffer(MainWindow, 0.f);
            if (!cbRes.has_value()) return;
            Rendering::CommandBuffer cb = eastl::move(cbRes.value());

            if (cb.Begin())
            {
                cb.BeginRendering(Rendering::RenderBeginOp::Clear);
                cb.BindGraphicsPipeline(testPipeline);
                cb.Draw(3);
                cb.EndRendering();
                auto res = cb.End();
            }

            UISystem->Render();

            auto res = renderCore->EndFrame();
        }
    }

}
}
