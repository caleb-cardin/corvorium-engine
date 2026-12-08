// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/array.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/optional.h"
#include "EASTL/set.h"

#include "GLFW/glfw3.h"
export module Windowing:System;
import :Window;
import Event;
import InputConsumer;
import RenderEvents;

namespace Corvorium::Windowing {

export class CRVM_API WindowSystem {
    inline static constexpr WindowId kMaxWindows = 16;
public:
    WindowSystem() = default;
    void Initialize(Input::IInputConsumer* InInputConsumer, Event::GlobalEventBus* EventHandler);

    ~WindowSystem();

    WindowSystem(const WindowSystem&) = delete;
    WindowSystem(WindowSystem&&) = default;
    WindowSystem& operator=(const WindowSystem&) = delete;
    WindowSystem& operator=(WindowSystem&&) = default;

    [[nodiscard]] bool IsInitialized() const {return Initialized;}

    void PollEvents();

    bool IsWindowClosed(const WindowId Index) { return !WindowArray[Index].has_value(); }

    eastl::optional<WindowId> NewWindow(u32 Width, u32 Height, const char* Title);
    void RemoveWindow(WindowId Index);

private:
    friend class Window;
    Input::IInputConsumer* InputConsumer{nullptr};
    Event::GlobalEventBus* EventBus{nullptr};
    void* RenderCtx{nullptr};

    eastl::array<eastl::optional<Window>, kMaxWindows> WindowArray{};
    eastl::set<WindowId> WindowsToDestroy{};
    eastl::array<bool, 4> GamepadConnections{};

    bool Initialized{false};

    bool OnRenderCreated(const Rendering::RenderCreatedEvent& Event);

    void PollGamepadState();
};

}
