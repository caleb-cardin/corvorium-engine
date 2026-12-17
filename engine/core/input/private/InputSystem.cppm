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
InputSystem::InputSystem() = default;
InputSystem::~InputSystem() = default;
InputSystem::InputSystem(InputSystem&&) noexcept = default;
InputSystem& InputSystem::operator=(InputSystem&&) noexcept = default;

void InputSystem::Initialize(Event::GlobalEventBus* EventBus)
{
    EventBus->Subscribe<Input::GamepadConnectionEvent>([](const Input::GamepadConnectionEvent& Event, void* UserData)-> bool {
        static_cast<InputSystem*>(UserData)->OnGamepadConnection(Event.Source, Event.Connected);
        return false;
    },
    Event::GlobalEventCategory::First,
    this);
}

void InputSystem::PollInput()
{
    eastl::swap(Published, Pending);
    Pending.clear();
    Filtered = Published;
    FrameInputClaims = {}; //DeviceFlags{0};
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

    const DeviceFlags requestedClaims = Listener->GetClaimedDevices();
    FrameInputClaims |= requestedClaims;
    FilterEvents(requestedClaims);

    Guard = GuardState::Ready;
    GuardListener = nullptr;
}


void InputSystem::Submit(InputRecord&& Record)
{
    Pending.emplace_back(eastl::forward<InputRecord>(Record));
}

void InputSystem::OnGamepadConnection(u8 Id, bool Connected) {}

void InputSystem::FilterEvents(DeviceFlags Claims)
{
    for (auto it = Filtered.cbegin(); it != Filtered.cend(); it++)
    {
        // TODO error C3547
        // if ((Claims & DeviceFlagBits::Key && EventTypeAnyOf<KeyRecord, TextRecord>{}(it->Record))
        //     || (Claims & DeviceFlagBits::Mouse && EventTypeAnyOf<MouseButtonRecord, MouseScrollRecord, MousePositionRecord>{}(it->Record))
        //     || (Claims & DeviceFlagBits::Gamepad && EventTypeAnyOf<GamepadAxisRecord, GamepadButtonRecord>{}(it->Record)))
        //     it = Filtered.erase(it);
    }
}
}
