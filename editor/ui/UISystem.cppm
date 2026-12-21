// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector_map.h"

#include "imgui.h"
export module UI:System;
import :WindowUI;
import Event;
import InputRecordListener;
import WindowEvents;
import Windowing;
import Rendering;

namespace Corvorium::UI {
class WindowBackend;
class RenderBackend;

export class UISystem final : public Input::IInputRecordListener {
public:
    UISystem();
    ~UISystem() override;

    UISystem(const UISystem&) = delete;
    UISystem& operator=(const UISystem&) = delete;

    UISystem(UISystem&&) noexcept;
    UISystem& operator=(UISystem&&) noexcept;

    void Initialize(Event::GlobalEventBus* InEventHandler, Windowing::WindowSystem* WindowSystem, Rendering::Renderer* Renderer);

    void InitializeWindow(Windowing::WindowId Window);

    void NewFrame(f32 DeltaTime) const;
    void Render(Windowing::WindowId Window) const;

    WindowUI* GetWindowUI(Windowing::WindowId Window);

private:
    // IInputRecordListener
    void Deliver(eastl::span<const Input::InputRecord> Records) override;
    Input::DeviceFlags GetClaimedDevices() override;

private:
    eastl::vector_map<Windowing::WindowId, ImGuiContext*> ContextMap{};
    eastl::unique_ptr<WindowBackend> upWindowBackend{nullptr};
    eastl::unique_ptr<RenderBackend> upRenderBackend{nullptr};

    eastl::vector_map<Windowing::WindowId, eastl::unique_ptr<WindowUI>> WindowUIs{};

    [[nodiscard]] bool OnWindowClosed(const Windowing::WindowCloseEvent& Event);
    [[nodiscard]] bool OnWindowFocused(const Windowing::WindowFocusEvent& Event) const;
    [[nodiscard]] bool OnCursorEntered(const Windowing::WindowCursorEnterEvent& Event) const;

};
}

