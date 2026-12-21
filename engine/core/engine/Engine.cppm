// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/fixed_vector.h"
export module CorvoriumEngine:Engine;
export import :Client;

export import Logging;
export import Event;
export import Time;
export import IO;
export import Windowing;
export import Input;
export import Rendering;
export import VFS;

namespace Corvorium {

export class CRVM_API Engine {
    inline static bool InstanceCreated = false;
public:
    static eastl::unique_ptr<Engine> CreateInstance();
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    Engine(Engine&&) noexcept = default;
    Engine& operator=(Engine&&) noexcept = default;

    void PostInit();
    void Tick(Client& TickClient);

    VFS::VirtualFileSystem& VFS() const;
    Event::GlobalEventBus& Events() const;
    Input::InputSystem& Input() const;
    Windowing::WindowSystem& Windows() const;
    Rendering::Renderer& Render() const;

    bool IsWindowActive(const Windowing::WindowId Window) const {return eastl::find(ActiveWindows.begin(), ActiveWindows.end(), Window) != ActiveWindows.end();}
    const Windowing::WindowVector& GetActiveWindows() const {return ActiveWindows;}

private:

    eastl::unique_ptr<VFS::VirtualFileSystem> FileSystem{nullptr};
    eastl::unique_ptr<Event::GlobalEventBus> EventBus{nullptr};
    eastl::unique_ptr<Input::InputSystem> InputSystem{nullptr};
    eastl::unique_ptr<Windowing::WindowSystem> WindowSystem{nullptr};
    eastl::unique_ptr<Rendering::Renderer> Renderer{nullptr};

    Windowing::WindowVector ActiveWindows{};

    Time::FrameTimer Timer{};

    Engine();

    void BeginWindows();
};

}

