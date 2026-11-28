// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "CorvoriumApi.h"
#include "common/Assert.hpp"
#include "shaders/TestStruct.h"

#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"

#include "common/Logging.hpp"
export module Application;
import Logging;
import Event;
import IO;
import OS;
import Rendering;
import RenderingCommon;
import VFS;

import std;

export namespace Corvorium {
class CRVM_API Application {
public:
    explicit Application(eastl::string&& AppName);
    virtual ~Application() = default;

    [[nodiscard]] bool IsInitialized() const;

    void Run();

protected:
    virtual void SomethingElse() = 0;

private:
    eastl::string Name;
    Log::Logger AppLogger;
    eastl::unique_ptr<Event::GlobalEventBus> EventBus{nullptr};
    eastl::unique_ptr<OS::OSSubsystem> OSSubsys{nullptr};
    eastl::unique_ptr<Rendering::IRenderCore> Rendering{nullptr};
    eastl::unique_ptr<VFS::VirtualFileSystem> FileSystem{nullptr};

    bool Initialized{false};

    OS::WindowHandle MainWindowHandle{};
};

Application::Application(eastl::string&& AppName)
    : Name{eastl::move(AppName)}
    , AppLogger{Name}
    , EventBus{eastl::make_unique<Event::GlobalEventBus>()}
    , OSSubsys{eastl::make_unique<OS::OSSubsystem>(EventBus.get())}
    , Rendering{Rendering::IRenderCore::CreateRenderCore(Rendering::RenderingAPI::Vulkan)}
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
        Rendering.reset();
        return;
    }

    Rendering::RenderCoreCreateParams params{};
    params.EventHandler = EventBus.get();
    params.MainWindow = windowManager->GetWindow(MainWindowHandle);
    params.FileProvider = FileSystem.get();

    params.ShaderIncludePaths.emplace_back("shaders://");
    params.ShaderIncludePaths.emplace_back("shaders://include");
    params.ShaderIncludePaths.emplace_back("shaders://include/shaders");
    params.ShaderIncludePaths.emplace_back("shaders://include/shaders/shared");
    if (Rendering->Initialize(params) != Rendering::RenderError::Success)
    {
        return;
    }

    Initialized = true;
}

bool Application::IsInitialized() const
{
    return Initialized;
}

void Application::Run()
{
    Rendering::ResultValue<Rendering::ShaderHandle> shaderRes = Rendering->ShaderCreate("shaders://Test2.slang");
    if (!shaderRes.has_value()) return;

    Rendering::GraphicsPipelineCreateParams graphicsParams{};
    graphicsParams.Module = shaderRes.value();
    graphicsParams.ColorBlend = Rendering::ColorBlendType::None;
    graphicsParams.DepthTest = Rendering::DepthTestType::Opaque;
    graphicsParams.Primitive = Rendering::PrimitiveType::TriangleList;

    Rendering::ResultValue<Rendering::PipelineHandle> pipelineRes = Rendering->PipelineCreate(graphicsParams);
    if (!pipelineRes.has_value()) return;

    Rendering::ImageHandle image{}; {
        auto imageFileRes = FileSystem->ReadFile("images://test2.png");
        if (!imageFileRes.has_value()) return;
        auto imageRes = IO::Image::DecodeImage(imageFileRes.value());
        if (!imageRes.has_value()) return;
        IO::ImageData imageData = eastl::move(imageRes.value());

        Rendering::ImageUsageFlags flags = Rendering::ImageUsageFlagBits::ShaderResource | Rendering::ImageUsageFlagBits::Upload;

        auto gpuImageRes = Rendering->ImageCreate(Rendering::Size2D{imageData.Width, imageData.Height}, Rendering::Format::RGBA8_Srgb, flags);
        if (!gpuImageRes.has_value()) return;
        image = gpuImageRes.value();

        Rendering::RenderError err = Rendering->ImageFillFromMemorySync(image, imageData.Data, Rendering::Format::RGBA8_Srgb);
        if (err != Rendering::RenderError::Success) return;
    }

    Rendering->TEST_Test2ShaderInfo(image, Rendering::SamplerPreset::LinearClamp);

    while (!OSSubsys->GetWindowManager()->IsWindowClosed(MainWindowHandle))
    {
        OS::WindowManager::PollEvents();

        if (!OSSubsys->GetWindowManager()->IsWindowClosed(MainWindowHandle) &&
            Rendering->BeginFrame(MainWindowHandle) == Rendering::RenderError::Success)
        {
            auto cb = Rendering->AllocateCommandBuffer(MainWindowHandle, 0);
            if (cb.has_value() && cb->Begin())
            {
                cb->BeginRendering();
                cb->BindGraphicsPipeline(pipelineRes.value());
                cb->TESTING_DrawTexturedTriangle();
                cb->EndRendering();
                bool success = cb->End();
                CRVM_ASSERT(success);
            }

            const Rendering::RenderError err = Rendering->EndFrame(MainWindowHandle);
            CRVM_ASSERT(err == Rendering::RenderError::Success);
        }
    }
}
}
