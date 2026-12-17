// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "imgui.h"
#include "imgui_internal.h"
#include "EASTL/algorithm.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector_map.h"
#include "EASTL/variant.h"

module UI:WindowBackend;
import InputTypes;
import Logging;
import Windowing;

namespace Corvorium::UI {
static Log::Logger WindowBackendLogger{"UIWindowBackend"};

struct WindowBackendData {
    ImGuiContext* Context{nullptr};
    Windowing::WindowId WindowId{static_cast<u8>(~0)};
    ImVec2 LastValidMousePos{0.0, 0.0};
    bool CursorEntered{};
};

static ImGuiKey ToImGuiKey(Input::InputKey Key)
{
    switch (Key)
    {
    case Input::InputKey::A: return ImGuiKey_A;
    case Input::InputKey::B: return ImGuiKey_B;
    case Input::InputKey::C: return ImGuiKey_C;
    case Input::InputKey::D: return ImGuiKey_D;
    case Input::InputKey::E: return ImGuiKey_E;
    case Input::InputKey::F: return ImGuiKey_F;
    case Input::InputKey::G: return ImGuiKey_G;
    case Input::InputKey::H: return ImGuiKey_H;
    case Input::InputKey::I: return ImGuiKey_I;
    case Input::InputKey::J: return ImGuiKey_J;
    case Input::InputKey::K: return ImGuiKey_K;
    case Input::InputKey::L: return ImGuiKey_L;
    case Input::InputKey::M: return ImGuiKey_M;
    case Input::InputKey::N: return ImGuiKey_N;
    case Input::InputKey::O: return ImGuiKey_O;
    case Input::InputKey::P: return ImGuiKey_P;
    case Input::InputKey::Q: return ImGuiKey_Q;
    case Input::InputKey::R: return ImGuiKey_R;
    case Input::InputKey::S: return ImGuiKey_S;
    case Input::InputKey::T: return ImGuiKey_T;
    case Input::InputKey::U: return ImGuiKey_U;
    case Input::InputKey::V: return ImGuiKey_V;
    case Input::InputKey::W: return ImGuiKey_W;
    case Input::InputKey::X: return ImGuiKey_X;
    case Input::InputKey::Y: return ImGuiKey_Y;
    case Input::InputKey::Z: return ImGuiKey_Z;
    case Input::InputKey::Space: return ImGuiKey_Space;
    case Input::InputKey::Comma: return ImGuiKey_Comma;
    case Input::InputKey::Period: return ImGuiKey_Period;
    case Input::InputKey::Slash: return ImGuiKey_Slash;
    case Input::InputKey::Semicolon: return ImGuiKey_Semicolon;
    case Input::InputKey::Apostrophe: return ImGuiKey_Apostrophe;
    case Input::InputKey::LeftBracket: return ImGuiKey_LeftBracket;
    case Input::InputKey::RightBracket: return ImGuiKey_RightBracket;
    case Input::InputKey::Backslash: return ImGuiKey_Backslash;
    case Input::InputKey::Tilde: return ImGuiKey_GraveAccent;
    case Input::InputKey::Num0: return ImGuiKey_0;
    case Input::InputKey::Num1: return ImGuiKey_1;
    case Input::InputKey::Num2: return ImGuiKey_2;
    case Input::InputKey::Num3: return ImGuiKey_3;
    case Input::InputKey::Num4: return ImGuiKey_4;
    case Input::InputKey::Num5: return ImGuiKey_5;
    case Input::InputKey::Num6: return ImGuiKey_6;
    case Input::InputKey::Num7: return ImGuiKey_7;
    case Input::InputKey::Num8: return ImGuiKey_8;
    case Input::InputKey::Num9: return ImGuiKey_9;
    case Input::InputKey::Minus: return ImGuiKey_Minus;
    case Input::InputKey::Equal: return ImGuiKey_Equal;
    case Input::InputKey::World1: return ImGuiKey_Oem102;
    case Input::InputKey::World2: return ImGuiKey_Oem102;
    case Input::InputKey::Escape: return ImGuiKey_Escape;
    case Input::InputKey::Tab: return ImGuiKey_Tab;
    case Input::InputKey::CapsLock: return ImGuiKey_CapsLock;
    case Input::InputKey::Backspace: return ImGuiKey_Backspace;
    case Input::InputKey::Enter: return ImGuiKey_Enter;
    case Input::InputKey::Insert: return ImGuiKey_Insert;
    case Input::InputKey::Delete: return ImGuiKey_Delete;
    case Input::InputKey::Home: return ImGuiKey_Home;
    case Input::InputKey::End: return ImGuiKey_End;
    case Input::InputKey::PageUp: return ImGuiKey_PageUp;
    case Input::InputKey::PageDown: return ImGuiKey_PageDown;
    case Input::InputKey::Up: return ImGuiKey_UpArrow;
    case Input::InputKey::Down: return ImGuiKey_DownArrow;
    case Input::InputKey::Right: return ImGuiKey_RightArrow;
    case Input::InputKey::Left: return ImGuiKey_LeftArrow;
    case Input::InputKey::F1: return ImGuiKey_F1;
    case Input::InputKey::F2: return ImGuiKey_F2;
    case Input::InputKey::F3: return ImGuiKey_F3;
    case Input::InputKey::F4: return ImGuiKey_F4;
    case Input::InputKey::F5: return ImGuiKey_F5;
    case Input::InputKey::F6: return ImGuiKey_F6;
    case Input::InputKey::F7: return ImGuiKey_F7;
    case Input::InputKey::F8: return ImGuiKey_F8;
    case Input::InputKey::F9: return ImGuiKey_F9;
    case Input::InputKey::F10: return ImGuiKey_F10;
    case Input::InputKey::F11: return ImGuiKey_F11;
    case Input::InputKey::F12: return ImGuiKey_F12;
    case Input::InputKey::F13: return ImGuiKey_F13;
    case Input::InputKey::F14: return ImGuiKey_F14;
    case Input::InputKey::F15: return ImGuiKey_F15;
    case Input::InputKey::F16: return ImGuiKey_F16;
    case Input::InputKey::F17: return ImGuiKey_F17;
    case Input::InputKey::F18: return ImGuiKey_F18;
    case Input::InputKey::F19: return ImGuiKey_F19;
    case Input::InputKey::F20: return ImGuiKey_F20;
    case Input::InputKey::F21: return ImGuiKey_F21;
    case Input::InputKey::F22: return ImGuiKey_F22;
    case Input::InputKey::F23: return ImGuiKey_F23;
    case Input::InputKey::F24: return ImGuiKey_F24;
    // case Input::InputKey::F25: return ImGuiKey_F25;
    case Input::InputKey::PrintScreen: return ImGuiKey_PrintScreen;
    case Input::InputKey::ScrollLock: return ImGuiKey_ScrollLock;
    case Input::InputKey::Pause: return ImGuiKey_Pause;
    case Input::InputKey::NumLock: return ImGuiKey_NumLock;
    case Input::InputKey::Numpad0: return ImGuiKey_Keypad0;
    case Input::InputKey::Numpad1: return ImGuiKey_Keypad1;
    case Input::InputKey::Numpad2: return ImGuiKey_Keypad2;
    case Input::InputKey::Numpad3: return ImGuiKey_Keypad3;
    case Input::InputKey::Numpad4: return ImGuiKey_Keypad4;
    case Input::InputKey::Numpad5: return ImGuiKey_Keypad5;
    case Input::InputKey::Numpad6: return ImGuiKey_Keypad6;
    case Input::InputKey::Numpad7: return ImGuiKey_Keypad7;
    case Input::InputKey::Numpad8: return ImGuiKey_Keypad8;
    case Input::InputKey::Numpad9: return ImGuiKey_Keypad9;
    case Input::InputKey::NumpadDecimal: return ImGuiKey_KeypadDecimal;
    case Input::InputKey::NumpadDivide: return ImGuiKey_KeypadDivide;
    case Input::InputKey::NumpadMultiply: return ImGuiKey_KeypadMultiply;
    case Input::InputKey::NumpadSubtract: return ImGuiKey_KeypadSubtract;
    case Input::InputKey::NumpadAdd: return ImGuiKey_KeypadAdd;
    case Input::InputKey::NumpadEnter: return ImGuiKey_KeypadEnter;
    case Input::InputKey::NumpadEqual: return ImGuiKey_KeypadEqual;
    case Input::InputKey::RightShift: return ImGuiKey_RightShift;
    case Input::InputKey::LeftShift: return ImGuiKey_LeftShift;
    case Input::InputKey::RightControl: return ImGuiKey_RightCtrl;
    case Input::InputKey::LeftControl: return ImGuiKey_LeftCtrl;
    case Input::InputKey::RightAlt: return ImGuiKey_RightAlt;
    case Input::InputKey::LeftAlt: return ImGuiKey_LeftAlt;
    case Input::InputKey::RightSuper: return ImGuiKey_RightSuper;
    case Input::InputKey::LeftSuper: return ImGuiKey_LeftSuper;
    case Input::InputKey::Menu: return ImGuiKey_Menu;
    default:
        CRVM_LOG(WindowBackendLogger, kWarning, "Unhandled input key");
        return ImGuiKey_None;
    }
}

class WindowBackend {
    static constexpr f32 kFloatMax = FLT_MAX;

public:
    WindowBackend(Windowing::WindowSystem* InWindowSystem)
        : pWindowSystem{InWindowSystem}
    {}

    ~WindowBackend()
    {
        for (auto& [window, ctx]: ContextMap)
        {
            ImGui::DestroyContext(ctx->Context);
            ctx->Context = nullptr;
        }
    }

    WindowBackend(const WindowBackend&) = default;
    WindowBackend& operator=(const WindowBackend&) = default;

    WindowBackend(WindowBackend&&) = default;
    WindowBackend& operator=(WindowBackend&&) = default;

    void InitializeWindow(Windowing::WindowId Window, ImGuiContext* Context);
    void TeardownWindow(Windowing::WindowId Window);
    void ProcessInputRecord(const Input::InputRecord& Record);
    void OnWindowFocused(Windowing::WindowId Window, bool Focused);
    void OnCursorEntered(Windowing::WindowId Window, bool Entered);
    void NewFrame(f32 DeltaTime);

private:
    using ContextMapType = eastl::vector_map<Windowing::WindowId, eastl::unique_ptr<WindowBackendData>>;
    Windowing::WindowSystem* pWindowSystem{nullptr};
    ContextMapType ContextMap{};

    WindowBackendData* GetBackendData(const Windowing::WindowId Window)
    {
        if (!ContextMap.contains(Window)) return nullptr;
        return ContextMap.find(Window)->second.get();
    }

    static void UpdateKeyModifiers(ImGuiIO& IO, const Input::KeyModFlags Flags)
    {
        IO.AddKeyEvent(ImGuiMod_Ctrl, Flags & Input::KeyModFlagBits::Ctrl);
        IO.AddKeyEvent(ImGuiMod_Shift, Flags & Input::KeyModFlagBits::Shift);
        IO.AddKeyEvent(ImGuiMod_Alt, Flags & Input::KeyModFlagBits::Alt);
        IO.AddKeyEvent(ImGuiMod_Super, Flags & Input::KeyModFlagBits::Super);
    }
};

void WindowBackend::InitializeWindow(const Windowing::WindowId Window, ImGuiContext* Context)
{
    if (ContextMap.contains(Window)) return;

    auto [it, success] = ContextMap.insert(Window);
    CRVM_ASSERT(success);

    WindowBackendData bd{};
    bd.Context = Context;
    bd.WindowId = Window;

    it->second = eastl::make_unique<WindowBackendData>(eastl::move(bd));
}

void WindowBackend::TeardownWindow(Windowing::WindowId Window)
{
    if (!ContextMap.contains(Window)) return;
    ContextMap.erase(Window);
}

void WindowBackend::ProcessInputRecord(const Input::InputRecord& Record)
{
    if (!ContextMap.contains(Record.Source)) return;

    ImGuiContext* context = ContextMap.find(Record.Source)->second->Context;
    auto& io = ImGui::GetIO(context);

    if (const Input::KeyRecord* key = eastl::get_if<Input::KeyRecord>(&Record.Record))
    {
        if (key->Action != Input::InputAction::Press && key->Action != Input::InputAction::Release) return;

        UpdateKeyModifiers(io, key->Modifiers);
        io.AddKeyEvent(ToImGuiKey(key->Key), key->Action == Input::InputAction::Press);
    }
    else if (const Input::TextRecord* text = eastl::get_if<Input::TextRecord>(&Record.Record))
    {
        io.AddInputCharacter(text->Character);
    }
    else if (const Input::MouseButtonRecord* mouseButton = eastl::get_if<Input::MouseButtonRecord>(&Record.Record))
    {
        const auto button = static_cast<int>(mouseButton->Button);
        if (button >= ImGuiMouseButton_COUNT) return;

        UpdateKeyModifiers(io, mouseButton->Modifiers);
        io.AddMouseButtonEvent(button, mouseButton->Action == Input::InputAction::Press);
    }
    else if (const Input::MousePositionRecord* mousePos = eastl::get_if<Input::MousePositionRecord>(&Record.Record))
    {
        WindowBackendData* bd = GetBackendData(Record.Source);
        if (bd == nullptr) return;

        io.AddMousePosEvent(mousePos->Position.X, mousePos->Position.Y);
        bd->LastValidMousePos = {mousePos->Position.X, mousePos->Position.Y};
    }
    else if (const Input::MouseScrollRecord* mouseScroll = eastl::get_if<Input::MouseScrollRecord>(&Record.Record))
    {
        io.AddMouseWheelEvent(mouseScroll->WheelDelta.X, mouseScroll->WheelDelta.Y);
    }
    else
    {
        CRVM_LOG(WindowBackendLogger, kWarning, "Unhandled input record type");
    }
}

void WindowBackend::OnWindowFocused(const Windowing::WindowId Window, const bool Focused)
{
    if (!ContextMap.contains(Window)) return;

    ImGuiContext* context = ContextMap.find(Window)->second->Context;
    auto& io = ImGui::GetIO(context);

    io.AddFocusEvent(Focused);
}

void WindowBackend::OnCursorEntered(const Windowing::WindowId Window, const bool Entered)
{
    if (!ContextMap.contains(Window)) return;

    auto* bd = ContextMap.find(Window)->second.get();
    auto& io = ImGui::GetIO(bd->Context);

    if (Entered)
    {
        bd->CursorEntered = true;
        io.AddMousePosEvent(bd->LastValidMousePos.x, bd->LastValidMousePos.y);
    }
    else if (bd->CursorEntered)
    {
        bd->CursorEntered = false;
        io.AddMousePosEvent(-kFloatMax, -kFloatMax);
    }
}

void WindowBackend::NewFrame(const f32 DeltaTime)
{
    CRVM_ASSERT(pWindowSystem);
    for (const auto& [window, upData]: ContextMap)
    {
        const auto it = ContextMap.find(window);
        if (it == ContextMap.end()) continue;
        ImGuiContext* context = it->second->Context;
        ImGui::SetCurrentContext(context);
        auto& io = ImGui::GetIO(context);

        io.DeltaTime = DeltaTime;

        const auto size = pWindowSystem->GetWindowSize(window);
        io.DisplaySize = ImVec2{static_cast<f32>(size.X), static_cast<f32>(size.Y)};

        const auto fbSize = pWindowSystem->GetWindowFrameSize(window);
        io.DisplayFramebufferScale = {
            (size.X > 0) ? static_cast<f32>(fbSize.X) / io.DisplaySize.x : 1.0f,
            (size.Y > 0) ? static_cast<f32>(fbSize.Y) / io.DisplaySize.y : 1.0f
        };

        ImGui::NewFrame();
    }
}

}
