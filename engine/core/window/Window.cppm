// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "GLFW/glfw3.h"
export module Windowing:Window;

import CommonTypes;
import InputConsumer;
import Event;

namespace Corvorium::Windowing {
export using WindowId = Input::WindowId;

export class WindowSystem;

struct WindowCallbackData {
    WindowId WindowIndex{WindowId(~0)};
    WindowSystem* WindowSystem{nullptr};
    Input::IInputConsumer* InputConsumer{nullptr};
    Event::GlobalEventBus* EventBus{nullptr};
};

export class CRVM_API Window {
public:
    Window() = default;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = default;
    Window& operator=(Window&&) = default;

    ~Window()
    {
        glfwDestroyWindow(pWindow);
    }

    [[nodiscard]] bool ShouldClose() const { return glfwWindowShouldClose(pWindow); }

    [[nodiscard]] void* GetWindowRaw() const { return pWindow; }
    [[nodiscard]] WindowId GetWindowId() const { return CallbackData.WindowIndex; }

    void GetFramebufferSize(u32& Width, u32& Height) const
    {
        i32 iWidth, iHeight;
        glfwGetFramebufferSize(pWindow, &iWidth, &iHeight);
        Width = static_cast<u32>(iWidth);
        Height = static_cast<u32>(iHeight);
    }

private:
    friend class WindowSystem;
    Auto<GLFWwindow*> pWindow{nullptr};
    WindowCallbackData CallbackData{};

    struct WindowCreateParams {
        WindowId Id;
        WindowSystem* WindowSystem{nullptr};
        Input::IInputConsumer* InputConsumer{nullptr};
        Event::GlobalEventBus* EventBus{nullptr};
        void* RenderCtx{};
        u32 Width{};
        u32 Height{};
        const char* Title{nullptr};
    };

    void Initialize(const WindowCreateParams& Params);
};
}
