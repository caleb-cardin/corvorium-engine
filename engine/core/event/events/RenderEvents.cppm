// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "event/EventType.hpp"
export module RenderEvents;
import EventType;

namespace Corvorium::Rendering {

export using RenderContextPtr = void*;

export struct RenderCreatedEvent {
    DECLARE_EVENT_TYPE_TRAITS(Corvorium::Rendering::RenderCreatedEvent);
    RenderContextPtr RenderCtx;
};
}

