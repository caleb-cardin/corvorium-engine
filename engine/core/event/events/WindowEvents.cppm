// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "event/EventType.hpp"
export module WindowEvents;
import EventType;

namespace Corvorium::Windowing {

export using WindowId = u8;

export struct WindowOpenEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Windowing::WindowOpenEvent);
    WindowId WindowId;
    void* Surface;
};

export struct WindowFramebufferResizeEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Windowing::WindowResizeEvent);
    WindowId WindowId;
    u32 Width{};
    u32 Height{};
};

export struct WindowCloseEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Windowing::WindowCloseEvent);
    WindowId WindowId;
};

export struct WindowFocusEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Windowing::WindowFocusEvent);
    WindowId WindowId;
    bool IsFocused;
};

export struct WindowCursorEnterEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Windowing::WindowCursorEnterEvent);
    WindowId WindowId;
    bool Entered;
};
}

