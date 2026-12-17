// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "imgui.h"
module UI:WindowUIImpl;
import :WindowUI;

namespace Corvorium::UI {
void WindowUI::Draw()
{
    CRVM_ASSERT(pContext);
    ImGui::SetCurrentContext(pContext);
    ImGui::NewFrame();

    ImGui::ShowDemoWindow();
}

WindowUI::WindowUI(ImGuiContext* Context)
    : pContext{Context}
{
    ImGui::SetCurrentContext(pContext);
    ImGuiIO& io = ImGui::GetIO();
    ImGuiViewport* vp = ImGui::GetMainViewport();

    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

}
}
