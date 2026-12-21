// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "imgui.h"
#include "imgui_internal.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/variant.h"
module UI:SystemImpl;
import :System;
import :WindowBackend;
import :RenderBackend;
import WindowEvents;

namespace Corvorium::UI {
UISystem::UISystem() = default;
UISystem::~UISystem() = default;

UISystem::UISystem(UISystem&&) noexcept = default;

UISystem& UISystem::operator=(UISystem&&) noexcept = default;

void UISystem::Initialize(Event::GlobalEventBus* InEventHandler, Windowing::WindowSystem* WindowSystem, Rendering::Renderer* Renderer)
{
    upWindowBackend = eastl::make_unique<WindowBackend>(WindowSystem);
    upRenderBackend = eastl::make_unique<RenderBackend>(Renderer);

    InEventHandler->Subscribe<Windowing::WindowCloseEvent>(
        [](const Windowing::WindowCloseEvent& Event, void* UserData)-> bool {
            return static_cast<UISystem*>(UserData)->OnWindowClosed(Event);
        },
        Event::GlobalEventCategory::First,
        this
    );
    InEventHandler->Subscribe<Windowing::WindowFocusEvent>(
        [](const Windowing::WindowFocusEvent& Event, void* UserData)-> bool {
            return static_cast<UISystem*>(UserData)->OnWindowFocused(Event);
        },
        Event::GlobalEventCategory::First,
        this
    );
    InEventHandler->Subscribe<Windowing::WindowCursorEnterEvent>(
        [](const Windowing::WindowCursorEnterEvent& Event, void* UserData)-> bool {
            return static_cast<UISystem*>(UserData)->OnCursorEntered(Event);
        },
        Event::GlobalEventCategory::First,
        this
    );
}

void UISystem::InitializeWindow(const Windowing::WindowId Window)
{
    if (ContextMap.contains(Window)) return;

    ImGuiContext* newCtx = ImGui::CreateContext();
    upWindowBackend->InitializeWindow(Window, newCtx);
    upRenderBackend->InitializeWindow(Window, newCtx);
    ContextMap.emplace(Window, eastl::move(newCtx));
    WindowUIs.emplace(Window, eastl::make_unique<WindowUI>(WindowUI{Window, newCtx}));
}

void UISystem::NewFrame(const f32 DeltaTime) const
{
    upWindowBackend->NewFrame(DeltaTime);
    for (const auto& [key, windowUi]: WindowUIs)
    {
        windowUi->Build();
    }
}

void UISystem::Render(const Windowing::WindowId Window) const
{
    upRenderBackend->Render(Window);
}

WindowUI* UISystem::GetWindowUI(const Windowing::WindowId Window)
{
    if (!WindowUIs.contains(Window)) return nullptr;
    return WindowUIs.find(Window)->second.get();
}

void UISystem::Deliver(const eastl::span<const Input::InputRecord> Records)
{
    for (const auto& record: Records)
    {
        upWindowBackend->ProcessInputRecord(record);
    }
}

Input::DeviceFlags UISystem::GetClaimedDevices()
{
    Input::DeviceFlags claimFlags{0};
    for (const auto& [_, ctx]: ContextMap)
    {
        const ImGuiIO& io = ImGui::GetIO(ctx);
        if (io.WantCaptureKeyboard) claimFlags |= Input::DeviceFlagBits::Key;
        if (io.WantCaptureMouse) claimFlags |= Input::DeviceFlagBits::Mouse;
    }
    return claimFlags;
}

bool UISystem::OnWindowClosed(const Windowing::WindowCloseEvent& Event)
{
    if (ContextMap.contains(Event.WindowId))
    {
        ImGuiContext* ctx = ContextMap.find(Event.WindowId)->second;
        upWindowBackend->TeardownWindow(Event.WindowId);
        upRenderBackend->TeardownWindow(Event.WindowId);
        ImGui::DestroyContext(ctx);
        ContextMap.erase(Event.WindowId);
        auto it = eastl::find_if(WindowUIs.begin(),
                                 WindowUIs.end(),
                                 [ctx](const eastl::pair<Windowing::WindowId, eastl::unique_ptr<WindowUI>>& windowUI) {
                                     return windowUI.second->pContext == ctx;
                                 });
        WindowUIs.erase(it);
    }
    return false;
}

bool UISystem::OnWindowFocused(const Windowing::WindowFocusEvent& Event) const
{
    upWindowBackend->OnWindowFocused(Event.WindowId, Event.IsFocused);
    return false;
}

bool UISystem::OnCursorEntered(const Windowing::WindowCursorEnterEvent& Event) const
{
    upWindowBackend->OnCursorEntered(Event.WindowId, Event.Entered);
    return false;
}
}
