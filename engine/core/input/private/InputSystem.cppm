// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "EASTL/variant.h"
#include "EASTL/vector_map.h"
module Input:SystemImpl;
import :System;
import InputEvents;
import WindowEvents;

namespace Corvorium::Input {
void InputSystem::Initialize(Event::GlobalEventBus* EventBus)
{
    EventBus->Subscribe<Input::GamepadConnectionEvent>([](const Input::GamepadConnectionEvent& Event, void* UserData)-> bool {
        static_cast<InputSystem*>(UserData)->OnGamepadConnection(Event.Source, Event.Connected);
        return false;
    },
    Event::GlobalEventCategory::First,
    this);
}

void InputSystem::Update()
{
    eastl::swap(Published, Pending);
    Pending.clear();
    Pending = Published;
    FrameInputClaims = {};//DeviceFlags{0};
}

void InputSystem::Deliver(IInputRecordListener* Listener)
{
    CRVM_ASSERT(Listener);
    CRVM_ASSERT(Guard == GuardState::Ready);
    CRVM_ASSERT(GuardListener == nullptr);

    Listener->Deliver(Filtered);

    Guard = GuardState::Delivered;
    GuardListener = Listener;
}

void InputSystem::Commit(IInputRecordListener* Listener)
{
    CRVM_ASSERT(Listener);
    CRVM_ASSERT(Guard == GuardState::Delivered);
    CRVM_ASSERT(GuardListener == Listener);

    const DeviceFlags requestedClaims = Listener->Commit();
    const DeviceFlags blocked = FrameInputClaims & requestedClaims;
    if (blocked)
        Listener->Block(blocked);

    FrameInputClaims |= requestedClaims;
    FilterEvents(requestedClaims & ~blocked);

    Guard = GuardState::Ready;
    GuardListener = nullptr;
}


void InputSystem::Submit(InputRecord&& Record)
{
    Pending.emplace_back(eastl::forward<InputRecord>(Record));
}

void InputSystem::OnGamepadConnection(u8 Id, bool Connected) {}

template<typename... Ts>
struct EventTypeAnyOf {
    constexpr bool operator()(const InputRecordVariant& EventVariant) const
    {
        return (eastl::holds_alternative<Ts>(EventVariant) || ...);
    }
};

inline static constexpr auto IsKeyboardRecord = EventTypeAnyOf<KeyRecord, TextRecord>{};
inline static constexpr auto IsMouseRecord = EventTypeAnyOf<MouseButtonRecord, MousePositionRecord, MouseScrollRecord>{};
inline static constexpr auto IsGamepadRecord = EventTypeAnyOf<GamepadButtonRecord, GamepadAxisRecord>{};

void InputSystem::FilterEvents(DeviceFlags Claims)
{
    for (auto it = Filtered.cbegin(); it != Filtered.cend(); it++)
    {
        if ((Claims & DeviceFlagBits::Key && IsKeyboardRecord(it->Record))
            || (Claims & DeviceFlagBits::Mouse && IsMouseRecord(it->Record))
            || (Claims & DeviceFlagBits::Gamepad && IsGamepadRecord(it->Record)))
            it = Filtered.erase(it);
    }
}
}
