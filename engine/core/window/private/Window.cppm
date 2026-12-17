// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "vulkan/vulkan.h"
#include "GLFW/glfw3.h"
module Windowing:WindowImpl;
import :Window;
import :System;
import WindowEvents;

namespace Corvorium::Windowing {

namespace Internal {
void FramebufferResizeCallback(GLFWwindow* WindowRaw, i32 Width, const i32 Height);
void WindowCloseCallback(GLFWwindow* WindowRaw);
void WindowFocusCallback(GLFWwindow* WindowRaw, i32 Focused);
void KeyCallback(GLFWwindow* WindowRaw, const i32 Key, const i32 Scancode, const i32 Action, const i32 Mods);
void TextCallback(GLFWwindow* WindowRaw, const u32 Unicode);
void MouseButtonCallback(GLFWwindow* WindowRaw, const i32 Button, const i32 Action, const i32 Mods);
void MouseScrollCallback(GLFWwindow* WindowRaw, const f64 DeltaX, const f64 DeltaY);
void MousePositionCallback(GLFWwindow* WindowRaw, const f64 Xpos, const f64 Ypos);
}

void Window::Initialize(const WindowCreateParams& Params)
{
    CallbackData.WindowIndex = Params.Id;
    CallbackData.WindowSystem = Params.WindowSystem;
    CallbackData.InputConsumer = Params.InputConsumer;
    CallbackData.EventBus = Params.EventBus;

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    pWindow = glfwCreateWindow(static_cast<i32>(Params.Width), static_cast<i32>(Params.Height), Params.Title, nullptr, nullptr);

    if (Params.RenderCtx)
    {
        VkSurfaceKHR surface;
        glfwCreateWindowSurface(static_cast<VkInstance>(Params.RenderCtx), pWindow, nullptr, &surface);
        CallbackData.EventBus->Signal(Windowing::WindowOpenEvent{.WindowId = CallbackData.WindowIndex, .Surface = surface});
    }
    else
    {
        // windows native
    }

    glfwSetWindowUserPointer(pWindow, &CallbackData);
    glfwSetFramebufferSizeCallback(pWindow, Internal::FramebufferResizeCallback);
    glfwSetWindowCloseCallback(pWindow, Internal::WindowCloseCallback);
    glfwSetWindowFocusCallback(pWindow, Internal::WindowFocusCallback);
    glfwSetKeyCallback(pWindow, Internal::KeyCallback);
    glfwSetCharCallback(pWindow, Internal::TextCallback);
    glfwSetMouseButtonCallback(pWindow, Internal::MouseButtonCallback);
    glfwSetScrollCallback(pWindow, Internal::MouseScrollCallback);
    glfwSetCursorPosCallback(pWindow, Internal::MousePositionCallback);
}
}
