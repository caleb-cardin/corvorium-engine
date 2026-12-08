// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "EASTL/array.h"
#include "EASTL/optional.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/variant.h"
#include "EASTL/vector.h"
module Input:PhysicalState;
import :Types;

namespace Corvorium::Input {
struct KeyState {
    bool IsDown{false};
    u8 PressCount{0};
    u8 ReleaseCount{0};
    void Reset()
    {
        PressCount = 0;
        ReleaseCount = 0;
    }
};

struct MouseState {
    eastl::array<KeyState, u32(MouseButton::COUNT)> ButtonStates{};

    WindowId Window{0}; // because mouse position is relative to the window which produced the position
    InputAxis2D Position{};

    InputAxis2D WheelDelta{};
};

class PhysicalState {
public:
    void Reset();
    void ProcessInputs(const eastl::vector<InputRecord>& Inputs);

    [[nodiscard]] KeyState GetKeyState(InputKey InKey) const;
    [[nodiscard]] KeyState GetMouseButtonState(MouseButton Button) const;
    [[nodiscard]] eastl::optional<InputAxis2D> GetMousePosition(WindowId Window) const;
    [[nodiscard]] InputAxis2D GetMouseWheelDelta() const;
    [[nodiscard]] KeyState GetGamepadButtonState(GamepadId Id, GamepadButton Button) const;
    [[nodiscard]] InputAxis2D GetGamepadAxis(GamepadId Id, GamepadAxis Axis) const;

private:
    struct GamepadState {
        eastl::array<KeyState, u32(GamepadButton::COUNT)> ButtonStates{};
        eastl::array<InputAxis2D, u32(GamepadAxis::COUNT)> Axes{};
    };

    MouseState MouseState{};
    eastl::array<KeyState, u32(InputKey::COUNT)> KeyStates{};
    eastl::array<eastl::optional<GamepadState>, 4> GamepadStates{};
};

void PhysicalState::Reset()
{
    for (auto& state : KeyStates)
    {
        state.Reset();
    }
    for (auto& state : MouseState.ButtonStates)
    {
        state.Reset();
    }
    MouseState.WheelDelta = {};
    for (auto& opt: GamepadStates)
    {
        if (!opt.has_value()) continue;
        for (auto& state : opt.value().ButtonStates)
        {
            state.Reset();
        }
    }
}

void PhysicalState::ProcessInputs(const eastl::vector<InputRecord>& Inputs)
{
    for (const auto& e : Inputs)
    {
        auto producer = e.Source;
        eastl::visit([this, producer](const auto& Event) {
            using EventT = eastl::decay_t<decltype(Event)>;

            if constexpr (eastl::is_same_v<EventT, KeyRecord>)
            {
                const KeyRecord& event = Event;
                CRVM_ASSERT(u32(event.Key) < u32(InputKey::COUNT));
                switch (event.Action)
                {
                case InputAction::Press:
                    this->KeyStates[u32(event.Key)].IsDown = true;
                    this->KeyStates[u32(event.Key)].PressCount++;
                    break;
                case InputAction::Release:
                    this->KeyStates[u32(event.Key)].IsDown = false;
                    this->KeyStates[u32(event.Key)].ReleaseCount++;
                    break;
                default:
                    break;
                }
            }
            else if constexpr (eastl::is_same_v<EventT, MouseButtonRecord>)
            {
                const MouseButtonRecord& event = Event;
                CRVM_ASSERT(u32(event.Button) < u32(MouseButton::COUNT));
                switch (event.Action) {
                case InputAction::Press:
                    this->MouseState.ButtonStates[u32(event.Button)].IsDown = true;
                    this->MouseState.ButtonStates[u32(event.Button)].PressCount++;
                    break;
                case InputAction::Release:
                    this->MouseState.ButtonStates[u32(event.Button)].IsDown = false;
                    this->MouseState.ButtonStates[u32(event.Button)].ReleaseCount++;
                    break;
                default:
                    break;
                }

            }
            else if constexpr (eastl::is_same_v<EventT, MousePositionRecord>)
            {
                const MousePositionRecord& event = Event;
                this->MouseState.Position = event.Position;
                this->MouseState.Window = producer;
            }
            else if constexpr (eastl::is_same_v<EventT, MouseScrollRecord>)
            {
                const MouseScrollRecord& event = Event;
                this->MouseState.WheelDelta += event.WheelDelta;
            }
            else if constexpr (eastl::is_same_v<EventT, GamepadButtonRecord>)
            {
                const GamepadButtonRecord& event = Event;
                CRVM_ASSERT(u32(event.Button) < u32(GamepadButton::COUNT));
                CRVM_ASSERT(producer < 4); // TODO gamepad max connection config
                CRVM_ASSERT(this->GamepadStates[producer].has_value());
                switch (event.Action)
                {
                case InputAction::Press:
                    this->GamepadStates[u32(producer)].value().ButtonStates[u32(event.Button)].IsDown = true;
                    this->GamepadStates[u32(producer)].value().ButtonStates[u32(event.Button)].PressCount++;
                    break;
                case InputAction::Release:
                    this->GamepadStates[u32(producer)].value().ButtonStates[u32(event.Button)].IsDown = false;
                    this->GamepadStates[u32(producer)].value().ButtonStates[u32(event.Button)].ReleaseCount++;
                    break;
                default:
                    break;
                }
            }
            else if constexpr (eastl::is_same_v<EventT, GamepadAxisRecord>)
            {
                const GamepadAxisRecord& event = Event;
                CRVM_ASSERT(producer < 4); // TODO gamepad max connection config
                CRVM_ASSERT(this->GamepadStates[producer].has_value());
                CRVM_ASSERT(u32(event.Axis) < u32(GamepadAxis::COUNT));
                this->GamepadStates[u32(producer)].value().Axes[u32(event.Axis)] = event.Value;
            }
            else if constexpr (eastl::is_same_v<EventT, TextRecord>)
            {
                return;
            }
            else
            {
                static_assert(false, "Unknown input event type");
            }

        }, e.Record);
    }
}

KeyState PhysicalState::GetKeyState(InputKey InKey) const
{
    if (InKey >= InputKey::COUNT) return {};
    return KeyStates[u32(InKey)];
}

KeyState PhysicalState::GetMouseButtonState(MouseButton Button) const
{
    if (Button >= MouseButton::COUNT) return {};
    return MouseState.ButtonStates[u32(Button)];
}

eastl::optional<InputAxis2D> PhysicalState::GetMousePosition(WindowId Window) const
{
    if (Window == MouseState.Window)
        return MouseState.Position;
    return {};
}

InputAxis2D PhysicalState::GetMouseWheelDelta() const
{
    return MouseState.WheelDelta;
}

KeyState PhysicalState::GetGamepadButtonState(GamepadId Id, GamepadButton Button) const
{
    return {};
}

InputAxis2D PhysicalState::GetGamepadAxis(GamepadId Id, GamepadAxis Axis) const
{
    return {};
}

}
