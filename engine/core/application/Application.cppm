// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"

#include "common/Logging.hpp"
export module Application;
import Logging;
import Event;
import IO;
import OS;
import Rendering;
import VFS;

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
    eastl::unique_ptr<OS::OSSubsystem> OSSubsys{nullptr};
    eastl::unique_ptr<VFS::VirtualFileSystem> FileSystem{nullptr};
    eastl::unique_ptr<Rendering::Renderer> Renderer{nullptr};

    bool Initialized{false};

    OS::WindowHandle MainWindowHandle{};
};

Application::Application(eastl::string&& AppName)
    : Name{eastl::move(AppName)}
    , AppLogger{Name}
    , EventBus{eastl::make_unique<Event::GlobalEventBus>()}
    , OSSubsys{eastl::make_unique<OS::OSSubsystem>(EventBus.get())}
    , FileSystem{eastl::make_unique<VFS::VirtualFileSystem>()}
{
    eastl::string physicalPath = (std::filesystem::current_path()
                                  / std::filesystem::path("resources")
                                  / std::filesystem::path("shaders")).string().c_str();
    FileSystem->Mount(physicalPath, "shaders");
    physicalPath = (std::filesystem::current_path()
                    / std::filesystem::path("resources")
                    / std::filesystem::path("images")).string().c_str();
    FileSystem->Mount(physicalPath, "images");

    auto* windowManager = OSSubsys->GetWindowManager();
    MainWindowHandle = windowManager->NewWindow(1600, 900, Name.c_str());
    if (MainWindowHandle == OS::WindowHandle::kInvalidHandle)
    {
        return;
    }

    Rendering::RenderCreateParams params{};
    auto resolved = FileSystem->ResolveVirtualPath("shaders://");
    CRVM_ASSERT(resolved.has_value());
    params.ShaderIncludePaths.emplace_back(eastl::move(resolved.value()));

    resolved = FileSystem->ResolveVirtualPath("shaders://include/shaders");
    CRVM_ASSERT(resolved.has_value());
    params.ShaderIncludePaths.emplace_back(eastl::move(resolved.value()));
    Renderer = eastl::make_unique<Rendering::Renderer>(Rendering::RenderingAPI::Vulkan, EventBus.get(), params);

    Renderer->GetCore()->InitializeWindow(windowManager->GetWindow(MainWindowHandle));

    Initialized = true;
}

Application::~Application() = default;

bool Application::IsInitialized() const
{
    return Initialized;
}

void Application::Run()
{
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

    while (!OSSubsys->GetWindowManager()->IsWindowClosed(MainWindowHandle))
    {
        if (renderCore->BeginFrame() == Rendering::RenderResult::Success)
        {
            if (renderCore->BeginWindow(MainWindowHandle) != Rendering::RenderResult::Success)
            {
                renderCore->EndFrame();
                continue;
            }

            auto cbRes = renderCore->AllocateCommandBuffer(MainWindowHandle, 0.f);
            if (!cbRes.has_value()) return;
            Rendering::CommandBuffer cb = eastl::move(cbRes.value());

            if (cb.Begin())
            {
                cb.BeginRendering();
                cb.BindGraphicsPipeline(testPipeline);
                cb.Draw(3);
                cb.EndRendering();
                cb.End();
            }

            renderCore->EndFrame();
        }

        OS::WindowManager::PollEvents();
    }

}
}
