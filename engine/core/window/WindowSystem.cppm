// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/array.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/optional.h"
#include "EASTL/set.h"

export module Windowing:System;
import :Window;
import Event;
import InputConsumer;
import RenderEvents;
import Primitives;

namespace Corvorium::Windowing {

export constexpr WindowId kMaxWindows = 16;
export using WindowVector = eastl::fixed_vector<WindowId, kMaxWindows, false>;

export class CRVM_API WindowSystem {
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

    void GetAllWindows(WindowVector& OutWindows) const;

    [[nodiscard]] bool IsWindowClosed(const WindowId Window) { return !WindowArray[Window].has_value(); }

    [[nodiscard]] Size2Du GetWindowSize(WindowId Window) const;
    [[nodiscard]] Size2Du GetWindowFrameSize(WindowId Window) const;
    [[nodiscard]] Size2Df GetWindowContentScale(WindowId Window) const;

    [[nodiscard]] eastl::optional<WindowId> NewWindow(u32 Width, u32 Height, const char* Title);
    void RemoveWindow(WindowId Window);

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
