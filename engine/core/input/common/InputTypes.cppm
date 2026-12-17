// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/FlagTypeMacro.hpp"
#include "EASTL/variant.h"
export module InputTypes;
import TypeDefs;
import Flags;

namespace Corvorium {
namespace Input {
export using ProducerId = u8;
export using GamepadId = ProducerId;
export using WindowId = ProducerId;

export enum class InputKey : u8 {
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Space,
    Comma,
    Period,
    Slash,
    Semicolon,
    Apostrophe,
    LeftBracket,
    RightBracket,
    Backslash,
    Tilde,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Minus,
    Equal,

    World1,
    World2,

    Escape,
    Tab,
    CapsLock,
    Backspace,
    Enter,

    Insert,
    Delete,
    Home,
    End,
    PageUp,
    PageDown,

    Up,
    Down,
    Right,
    Left,

    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, F25,

    PrintScreen,
    ScrollLock,
    Pause,

    NumLock,
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
    NumpadDecimal,
    NumpadDivide,
    NumpadMultiply,
    NumpadSubtract,
    NumpadAdd,
    NumpadEnter,
    NumpadEqual,

    RightShift,
    LeftShift,
    RightControl,
    LeftControl,
    RightAlt,
    LeftAlt,
    RightSuper,
    LeftSuper,

    Menu,
    COUNT
};

export enum class KeyModFlagBits : u8 {
    None,
    Shift FLAG_BIT(0),
    Ctrl FLAG_BIT(1),
    Alt FLAG_BIT(2),
    Super FLAG_BIT(3),
    CapsLock FLAG_BIT(4),
    NumLock FLAG_BIT(5),
};

DECLARE_FLAG_TYPE_EXPORT(KeyModFlags, KeyModFlagBits, Input)

export enum class MouseButton : u8 {
    Mb1,
    Mb2,
    Mb3,
    Mb4,
    Mb5,
    Mb6,
    Mb7,
    Mb8,
    COUNT,

    Lmb = Mb1,
    Rmb = Mb2,
    Mmb = Mb3,
};

export enum class MouseAxis : u8 {
    Cursor,
    Scroll,
    COUNT,
};

export enum class CursorMode : u8 {
    Normal,
    Hidden,
    Locked,
};

export enum class GamepadButton : u8 {
    FaceUp,
    FaceDown,
    FaceLeft,
    FaceRight,
    LeftBumper,
    RightBumper,
    Back,
    Start,
    Guide,
    LeftThumb,
    RightThumb,
    DpadUp,
    DpadDown,
    DpadRight,
    DpadLeft,
    COUNT,

    XB_A = FaceDown,
    XB_B = FaceRight,
    XB_X = FaceLeft,
    XB_Y = FaceUp,

    PS_X = FaceDown,
    PS_Circle = FaceRight,
    PS_Square = FaceLeft,
    PS_Triangle = FaceUp
};

export enum class GamepadAxis : u8 {
    LeftStick,
    RightStick,
    LeftTrigger,
    RightTrigger,
    COUNT,
};

export enum class InputAction : u8 {
    None,
    Press,
    Release,
    Repeat
};

export struct CRVM_API InputAxis2D {
    f32 X{0.f};
    f32 Y{0.f};

    InputAxis2D& operator+=(const InputAxis2D& Rhs)
    {
        X += Rhs.X;
        Y += Rhs.Y;
        return *this;
    }
};

export CRVM_API InputAxis2D operator-(const InputAxis2D& Lhs, const InputAxis2D& Rhs)
{
    return {Lhs.X - Rhs.X, Lhs.Y - Rhs.Y};
}

export enum class DeviceFlagBits : u8 {
    None = 0,
    Key FLAG_BIT(0),
    Mouse FLAG_BIT(1),
    Gamepad FLAG_BIT(2)
};

DECLARE_FLAG_TYPE_EXPORT(DeviceFlags, DeviceFlagBits, Input);

export struct CRVM_API KeyRecord {
    InputKey Key;
    InputAction Action;
    KeyModFlags Modifiers;
};

export struct CRVM_API TextRecord {
    c32 Character;
};

export struct CRVM_API MouseButtonRecord {
    MouseButton Button;
    InputAction Action;
    KeyModFlags Modifiers;
};

export struct CRVM_API MousePositionRecord {
    InputAxis2D Position;
};

export struct CRVM_API MouseScrollRecord {
    InputAxis2D WheelDelta;
};

export struct CRVM_API GamepadButtonRecord {
    GamepadButton Button;
    InputAction Action;
};

export struct CRVM_API GamepadAxisRecord {
    GamepadAxis Axis;
    InputAxis2D Value;
};

export using InputRecordVariant = eastl::variant<
    KeyRecord,
    TextRecord,
    MouseButtonRecord,
    MousePositionRecord,
    MouseScrollRecord,
    GamepadButtonRecord,
    GamepadAxisRecord
>;

export struct CRVM_API InputRecord {
    ProducerId Source{};
    InputRecordVariant Record{};
};
}
}
