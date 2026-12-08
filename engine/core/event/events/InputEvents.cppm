// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "event/EventType.hpp"
export module InputEvents;
import EventType;

namespace Corvorium::Input {
export struct GamepadConnectionEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Input::GamepadConnectionEvent);
    u8 Source;
    bool Connected;
};
}

