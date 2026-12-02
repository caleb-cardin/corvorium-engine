// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "CorvoriumApi.h"
#include "common/Assert.hpp"
#include "shaders/TestStruct.slangh"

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
    params.MainWindow = windowManager->GetWindow(MainWindowHandle);

    auto resolved = FileSystem->ResolveVirtualPath("shaders://");
    CRVM_ASSERT(resolved.has_value());
    params.ShaderIncludePaths.emplace_back(eastl::move(resolved.value()));

    resolved = FileSystem->ResolveVirtualPath("shaders://include/shaders");
    params.ShaderIncludePaths.emplace_back(eastl::move(resolved.value()));
    CRVM_ASSERT(resolved.has_value());
    Renderer = eastl::make_unique<Rendering::Renderer>(Rendering::RenderingAPI::Vulkan, EventBus.get(), params);

    Initialized = true;
}

Application::~Application() = default;

bool Application::IsInitialized() const
{
    return Initialized;
}

void Application::Run()
{
    while (!OSSubsys->GetWindowManager()->IsWindowClosed(MainWindowHandle))
    {
        OS::WindowManager::PollEvents();

        if (Renderer->BeginFrame(MainWindowHandle))
        {
            Renderer->EndFrame(MainWindowHandle);
        }
    }

}
}
