// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/fixed_vector.h"
#include "EASTL/optional.h"
#include "EASTL/set.h"

#include "GLFW/glfw3.h"
module Windowing:SystemImpl;
import :System;
import :Log;
import InputEvents;
import RenderEvents;

namespace Corvorium::Windowing {
void WindowSystem::Initialize(Input::IInputConsumer* InInputConsumer, Event::GlobalEventBus* EventHandler)
{
    CRVM_ASSERT(InInputConsumer);
    CRVM_ASSERT(EventHandler);

    if (glfwInit())
    {
        Initialized = true;
    }

    InputConsumer = InInputConsumer;
    EventBus = EventHandler;

    EventHandler->Subscribe<Rendering::RenderCreatedEvent>(
    [](const Rendering::RenderCreatedEvent& Event, void* UserData)-> bool {
        return static_cast<WindowSystem*>(UserData)->OnRenderCreated(Event);
    },
    Event::GlobalEventCategory::First,
    this
    );
}

WindowSystem::~WindowSystem()
{
    for (auto& w : WindowArray)
    {
        if (w.has_value())
        {
            w.reset();
        }
    }
    glfwTerminate();
}

void WindowSystem::PollEvents()
{
    glfwPollEvents();
    PollGamepadState();
    for (auto i : WindowsToDestroy)
    {
        if (i >= WindowArray.size()) return;
        if (!WindowArray[i].has_value()) return;
        WindowArray[i].reset();
    }
}

void WindowSystem::GetAllWindows(WindowVector& OutWindows) const
{
    for (const auto& opt : WindowArray)
    {
        if (opt.has_value()) OutWindows.emplace_back(opt.value().GetWindowId());
    }
}

Size2Du WindowSystem::GetWindowSize(const WindowId Window) const
{
    CRVM_ASSERT(Window < kMaxWindows);
    CRVM_LOG_RETURN_IF(!WindowArray[Window].has_value(), {}, WindowLogger, kError, "Window not found");

    GLFWwindow* window = WindowArray[Window].value().pWindow;

    int w, h;
    glfwGetWindowSize(window, &w, &h);
    return {static_cast<Size2Du::Type>(w), static_cast<Size2Du::Type>(h)};
}

Size2Du WindowSystem::GetWindowFrameSize(const WindowId Window) const
{
    CRVM_ASSERT(Window < kMaxWindows);
    CRVM_LOG_RETURN_IF(!WindowArray[Window].has_value(), {}, WindowLogger, kError, "Window not found");

    GLFWwindow* window = WindowArray[Window].value().pWindow;

    int w, h;
    glfwGetFramebufferSize(window, &w, &h);
    return {static_cast<Size2Du::Type>(w), static_cast<Size2Du::Type>(h)};
}

Size2Df WindowSystem::GetWindowContentScale(const WindowId Window) const
{
    CRVM_ASSERT(Window < kMaxWindows);
    CRVM_LOG_RETURN_IF(!WindowArray[Window].has_value(), {}, WindowLogger, kError, "Window not found");

    GLFWwindow* window = WindowArray[Window].value().pWindow;

    Size2Df size{};
    glfwGetWindowContentScale(window, &size.X, &size.Y);
    return size;
}

eastl::optional<WindowId> WindowSystem::NewWindow(const u32 Width, const u32 Height, const char* Title)
{
    for (WindowId i = 0; auto& opt : WindowArray)
    {
        if (!opt.has_value())
        {
            auto& win = WindowArray[i].emplace();
            Window::WindowCreateParams params {i};
            params.WindowSystem = this;
            params.InputConsumer = InputConsumer;
            params.EventBus = EventBus;
            params.RenderCtx = RenderCtx;
            params.Width = Width;
            params.Height = Height;
            params.Title = Title;
            win.Initialize(params);
            return i;
        }
        ++i;
    }
    CRVM_LOG(WindowLogger, kError, "Failed to create window: maximum window count reached");
    return {};
}

void WindowSystem::RemoveWindow(WindowId Index)
{
    WindowsToDestroy.insert(Index);
}

bool WindowSystem::OnRenderCreated(const Rendering::RenderCreatedEvent& Event)
{
    RenderCtx = Event.RenderCtx;
    return false;
}

void WindowSystem::PollGamepadState()
{
    for (u8 id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_4; ++id)
    {
        bool isPresent = glfwJoystickPresent(int(id));
        if (isPresent != GamepadConnections[id])
        {
            GamepadConnections[id] = isPresent;
            EventBus->Signal(Input::GamepadConnectionEvent{.Source = id, .Connected = isPresent});
        }
    }
}
}
