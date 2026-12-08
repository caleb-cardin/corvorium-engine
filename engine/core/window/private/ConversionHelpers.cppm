// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "GLFW/glfw3.h"
module Windowing:ConversionHelpers;
import InputTypes;

namespace Corvorium::Windowing {
using namespace Input;

static_assert(static_cast<u8>(KeyModFlagBits::Shift) == static_cast<u8>(GLFW_MOD_SHIFT));
static_assert(static_cast<u8>(KeyModFlagBits::Ctrl) == static_cast<u8>(GLFW_MOD_CONTROL));
static_assert(static_cast<u8>(KeyModFlagBits::Alt) == static_cast<u8>(GLFW_MOD_ALT));
static_assert(static_cast<u8>(KeyModFlagBits::Super) == static_cast<u8>(GLFW_MOD_SUPER));
static_assert(static_cast<u8>(KeyModFlagBits::CapsLock) == static_cast<u8>(GLFW_MOD_CAPS_LOCK));
static_assert(static_cast<u8>(KeyModFlagBits::NumLock) == static_cast<u8>(GLFW_MOD_NUM_LOCK));

using GLFWKeyType = decltype(GLFW_KEY_SPACE);

InputKey FromGLFWKey(GLFWKeyType Key)
{
    switch (Key)
    {
    case GLFW_KEY_A: return InputKey::A;
    case GLFW_KEY_B: return InputKey::B;
    case GLFW_KEY_C: return InputKey::C;
    case GLFW_KEY_D: return InputKey::D;
    case GLFW_KEY_E: return InputKey::E;
    case GLFW_KEY_F: return InputKey::F;
    case GLFW_KEY_G: return InputKey::G;
    case GLFW_KEY_H: return InputKey::H;
    case GLFW_KEY_I: return InputKey::I;
    case GLFW_KEY_J: return InputKey::J;
    case GLFW_KEY_K: return InputKey::K;
    case GLFW_KEY_L: return InputKey::L;
    case GLFW_KEY_M: return InputKey::M;
    case GLFW_KEY_N: return InputKey::N;
    case GLFW_KEY_O: return InputKey::O;
    case GLFW_KEY_P: return InputKey::P;
    case GLFW_KEY_Q: return InputKey::Q;
    case GLFW_KEY_R: return InputKey::R;
    case GLFW_KEY_S: return InputKey::S;
    case GLFW_KEY_T: return InputKey::T;
    case GLFW_KEY_U: return InputKey::U;
    case GLFW_KEY_V: return InputKey::V;
    case GLFW_KEY_W: return InputKey::W;
    case GLFW_KEY_X: return InputKey::X;
    case GLFW_KEY_Y: return InputKey::Y;
    case GLFW_KEY_Z: return InputKey::Z;
    case GLFW_KEY_SPACE: return InputKey::Space;
    case GLFW_KEY_COMMA: return InputKey::Comma;
    case GLFW_KEY_PERIOD: return InputKey::Period;
    case GLFW_KEY_SLASH: return InputKey::Slash;
    case GLFW_KEY_SEMICOLON: return InputKey::Semicolon;
    case GLFW_KEY_APOSTROPHE: return InputKey::Apostrophe;
    case GLFW_KEY_LEFT_BRACKET: return InputKey::LeftBracket;
    case GLFW_KEY_RIGHT_BRACKET: return InputKey::RightBracket;
    case GLFW_KEY_BACKSLASH: return InputKey::Backslash;
    case GLFW_KEY_GRAVE_ACCENT: return InputKey::Tilde;
    case GLFW_KEY_0: return InputKey::Num0;
    case GLFW_KEY_1: return InputKey::Num1;
    case GLFW_KEY_2: return InputKey::Num2;
    case GLFW_KEY_3: return InputKey::Num3;
    case GLFW_KEY_4: return InputKey::Num4;
    case GLFW_KEY_5: return InputKey::Num5;
    case GLFW_KEY_6: return InputKey::Num6;
    case GLFW_KEY_7: return InputKey::Num7;
    case GLFW_KEY_8: return InputKey::Num8;
    case GLFW_KEY_9: return InputKey::Num9;
    case GLFW_KEY_MINUS: return InputKey::Minus;
    case GLFW_KEY_EQUAL: return InputKey::Equal;
    case GLFW_KEY_WORLD_1: return InputKey::World1;
    case GLFW_KEY_WORLD_2: return InputKey::World2;
    // Function
    case GLFW_KEY_ESCAPE: return InputKey::Escape;
    case GLFW_KEY_TAB: return InputKey::Tab;
    case GLFW_KEY_CAPS_LOCK: return InputKey::CapsLock;
    case GLFW_KEY_BACKSPACE: return InputKey::Backspace;
    case GLFW_KEY_ENTER: return InputKey::Enter;
    case GLFW_KEY_INSERT: return InputKey::Insert;
    case GLFW_KEY_DELETE: return InputKey::Delete;
    case GLFW_KEY_HOME: return InputKey::Home;
    case GLFW_KEY_END: return InputKey::End;
    case GLFW_KEY_PAGE_UP: return InputKey::PageUp;
    case GLFW_KEY_PAGE_DOWN: return InputKey::PageDown;
    case GLFW_KEY_UP: return InputKey::Up;
    case GLFW_KEY_DOWN: return InputKey::Down;
    case GLFW_KEY_RIGHT: return InputKey::Right;
    case GLFW_KEY_LEFT: return InputKey::Left;
    case GLFW_KEY_F1: return InputKey::F1;
    case GLFW_KEY_F2: return InputKey::F2;
    case GLFW_KEY_F3: return InputKey::F3;
    case GLFW_KEY_F4: return InputKey::F4;
    case GLFW_KEY_F5: return InputKey::F5;
    case GLFW_KEY_F6: return InputKey::F6;
    case GLFW_KEY_F7: return InputKey::F7;
    case GLFW_KEY_F8: return InputKey::F8;
    case GLFW_KEY_F9: return InputKey::F9;
    case GLFW_KEY_F10: return InputKey::F10;
    case GLFW_KEY_F11: return InputKey::F11;
    case GLFW_KEY_F12: return InputKey::F12;
    case GLFW_KEY_F13: return InputKey::F13;
    case GLFW_KEY_F14: return InputKey::F14;
    case GLFW_KEY_F15: return InputKey::F15;
    case GLFW_KEY_F16: return InputKey::F16;
    case GLFW_KEY_F17: return InputKey::F17;
    case GLFW_KEY_F18: return InputKey::F18;
    case GLFW_KEY_F19: return InputKey::F19;
    case GLFW_KEY_F20: return InputKey::F20;
    case GLFW_KEY_F21: return InputKey::F21;
    case GLFW_KEY_F22: return InputKey::F22;
    case GLFW_KEY_F23: return InputKey::F23;
    case GLFW_KEY_F24: return InputKey::F24;
    case GLFW_KEY_F25: return InputKey::F25;
    case GLFW_KEY_PRINT_SCREEN: return InputKey::PrintScreen;
    case GLFW_KEY_SCROLL_LOCK: return InputKey::ScrollLock;
    case GLFW_KEY_PAUSE: return InputKey::Pause;
    case GLFW_KEY_NUM_LOCK: return InputKey::NumLock;
    case GLFW_KEY_KP_0: return InputKey::Numpad0;
    case GLFW_KEY_KP_1: return InputKey::Numpad1;
    case GLFW_KEY_KP_2: return InputKey::Numpad2;
    case GLFW_KEY_KP_3: return InputKey::Numpad3;
    case GLFW_KEY_KP_4: return InputKey::Numpad4;
    case GLFW_KEY_KP_5: return InputKey::Numpad5;
    case GLFW_KEY_KP_6: return InputKey::Numpad6;
    case GLFW_KEY_KP_7: return InputKey::Numpad7;
    case GLFW_KEY_KP_8: return InputKey::Numpad8;
    case GLFW_KEY_KP_9: return InputKey::Numpad9;
    case GLFW_KEY_KP_DECIMAL: return InputKey::NumpadDecimal;
    case GLFW_KEY_KP_DIVIDE: return InputKey::NumpadDivide;
    case GLFW_KEY_KP_MULTIPLY: return InputKey::NumpadMultiply;
    case GLFW_KEY_KP_SUBTRACT: return InputKey::NumpadSubtract;
    case GLFW_KEY_KP_ADD: return InputKey::NumpadAdd;
    case GLFW_KEY_KP_ENTER: return InputKey::NumpadEnter;
    case GLFW_KEY_KP_EQUAL: return InputKey::NumpadEqual;
    case GLFW_KEY_RIGHT_SHIFT: return InputKey::RightShift;
    case GLFW_KEY_LEFT_SHIFT: return InputKey::LeftShift;
    case GLFW_KEY_RIGHT_CONTROL: return InputKey::RightControl;
    case GLFW_KEY_LEFT_CONTROL: return InputKey::LeftControl;
    case GLFW_KEY_RIGHT_ALT: return InputKey::RightAlt;
    case GLFW_KEY_LEFT_ALT: return InputKey::LeftAlt;
    case GLFW_KEY_RIGHT_SUPER: return InputKey::RightSuper;
    case GLFW_KEY_LEFT_SUPER: return InputKey::LeftSuper;
    case GLFW_KEY_MENU: return InputKey::Menu;
    default:
    {
        CRVM_ASSERT_MSG(false, "Unhandled key type!");
        return {};
    }
    }
}

using GLFWMouseButtonType = decltype(GLFW_MOUSE_BUTTON_1);
MouseButton FromGLFWMouseButton(GLFWMouseButtonType Button)
{
    switch (Button)
    {
    case GLFW_MOUSE_BUTTON_1: return MouseButton::Mb1;
    case GLFW_MOUSE_BUTTON_2: return MouseButton::Mb2;
    case GLFW_MOUSE_BUTTON_3: return MouseButton::Mb3;
    case GLFW_MOUSE_BUTTON_4: return MouseButton::Mb4;
    case GLFW_MOUSE_BUTTON_5: return MouseButton::Mb5;
    case GLFW_MOUSE_BUTTON_6: return MouseButton::Mb6;
    case GLFW_MOUSE_BUTTON_7: return MouseButton::Mb7;
    case GLFW_MOUSE_BUTTON_8: return MouseButton::Mb8;
    default:
    {
        CRVM_ASSERT_MSG(false, "Unhandled key type!");
        return {};
    }
    }
}

using GLFWActionType = decltype(GLFW_PRESS);
InputAction FromGLFWAction(GLFWActionType Action)
{
    if (Action == GLFW_PRESS) return InputAction::Press;
    if (Action == GLFW_RELEASE) return InputAction::Release;
    if (Action == GLFW_REPEAT) return InputAction::Repeat;
    CRVM_ASSERT_MSG(false, "Unhandled input key action");
    return {};
}

using GLFWModType = decltype(GLFW_MOD_SHIFT);
KeyModFlags FromGLFWMods(GLFWModType Mod)
{
    KeyModFlags Flags{KeyModFlagBits::None};
    if (Mod & GLFW_MOD_SHIFT) Flags |= KeyModFlagBits::Shift;
    if (Mod & GLFW_MOD_CONTROL) Flags |= KeyModFlagBits::Ctrl;
    if (Mod & GLFW_MOD_ALT) Flags |= KeyModFlagBits::Alt;
    if (Mod & GLFW_MOD_SUPER) Flags |= KeyModFlagBits::Super;
    if (Mod & GLFW_MOD_CAPS_LOCK) Flags |= KeyModFlagBits::CapsLock;
    if (Mod & GLFW_MOD_NUM_LOCK) Flags |= KeyModFlagBits::NumLock;
    return Flags;
}

}
