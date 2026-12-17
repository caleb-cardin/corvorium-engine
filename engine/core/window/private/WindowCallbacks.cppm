// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Logging.hpp"

#include "EASTL/utility.h"
#include "EASTL/variant.h"
#include "GLFW/glfw3.h"
module Windowing:Callbacks;
import :ConversionHelpers;
import :System;
import :Window;
import :Log;
import WindowEvents;

namespace Corvorium::Windowing::Internal {
void FramebufferResizeCallback(GLFWwindow* WindowRaw, i32 Width, const i32 Height)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    cbd->EventBus->Signal(
        WindowFramebufferResizeEvent{cbd->WindowIndex, static_cast<u32>(Width), static_cast<u32>(Height)}
    );
}

void WindowCloseCallback(GLFWwindow* WindowRaw)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    cbd->EventBus->Signal(
        WindowCloseEvent{cbd->WindowIndex}
    );

    cbd->WindowSystem->RemoveWindow(cbd->WindowIndex);
}

void WindowFocusCallback(GLFWwindow* WindowRaw, i32 Focused)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    cbd->EventBus->Signal(WindowFocusEvent{cbd->WindowIndex, Focused == GLFW_TRUE});
}

void CursorEnteredCallback(GLFWwindow* WindowRaw, i32 Entered)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    cbd->EventBus->Signal(WindowCursorEnterEvent{cbd->WindowIndex, Entered == GLFW_TRUE});
}

void KeyCallback(GLFWwindow* WindowRaw, const i32 Key, const i32 Scancode, const i32 Action, const i32 Mods)
{
    CRVM_LOG_RETURN_IF(Key == GLFW_KEY_UNKNOWN, /*void*/;, WindowLogger, kWarning, "Unknown key: Scancode={}", Scancode);
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));

    InputRecord record{};
    record.Source = cbd->WindowIndex;
    record.Record.emplace<KeyRecord>(FromGLFWKey(Key), FromGLFWAction(Action), FromGLFWMods(Mods));
    cbd->InputConsumer->Submit(eastl::move(record));
}

void TextCallback(GLFWwindow* WindowRaw, const u32 Unicode)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));

    InputRecord record{};
    record.Source = cbd->WindowIndex;
    record.Record.emplace<TextRecord>(static_cast<c32>(Unicode));
    cbd->InputConsumer->Submit(eastl::move(record));
}

void MouseButtonCallback(GLFWwindow* WindowRaw, const i32 Button, const i32 Action, const i32 Mods)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));

    InputRecord record{};
    record.Source = cbd->WindowIndex;
    record.Record.emplace<MouseButtonRecord>(FromGLFWMouseButton(Button), FromGLFWAction(Action), FromGLFWMods(Mods));
    cbd->InputConsumer->Submit(eastl::move(record));
}

void MouseScrollCallback(GLFWwindow* WindowRaw, const f64 DeltaX, const f64 DeltaY)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    InputRecord record{};
    record.Source = cbd->WindowIndex;
    record.Record.emplace<MouseScrollRecord>(InputAxis2D{static_cast<f32>(DeltaX), static_cast<f32>(DeltaY)});
    cbd->InputConsumer->Submit(eastl::move(record));
}

void MousePositionCallback(GLFWwindow* WindowRaw, const f64 Xpos, const f64 Ypos)
{
    const auto* cbd = static_cast<WindowCallbackData*>(glfwGetWindowUserPointer(WindowRaw));
    InputRecord record{};
    record.Source = cbd->WindowIndex;
    record.Record.emplace<MousePositionRecord>(InputAxis2D{static_cast<f32>(Xpos), static_cast<f32>(Ypos)});
    cbd->InputConsumer->Submit(eastl::move(record));
}
}
