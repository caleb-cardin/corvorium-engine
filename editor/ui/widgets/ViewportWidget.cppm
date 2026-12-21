// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "imgui.h"
export module UI:ViewportWidget;
import :WidgetBase;
import :WidgetInterfaces;
import :Utils;
import Rendering;
import Primitives;

import std;

namespace Corvorium::UI {

export class ViewportWidget final : public WidgetBase {
public:
    explicit ViewportWidget(Rendering::RenderTarget* Target);

protected:
    static constexpr auto kDefaultRegion{RegionLocation::Center};

    // ==================================================================
    // WidgetBase
    // ==================================================================

    void PreBuild() override;
    void BuildContent() override;
    void PostBuild() override;

private:
    Rendering::RenderTarget* pRenderTarget{};

};

ViewportWidget::ViewportWidget(Rendering::RenderTarget* Target)
    : pRenderTarget{Target}
{
    StringId = std::format("Viewport###{}", Id).c_str(); // TODO : Format string
    LastDockedRegion = kDefaultRegion;
    OpenFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
}

void ViewportWidget::PreBuild()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
}

void ViewportWidget::BuildContent()
{
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    const Size2Du neededSize = {static_cast<u32>(size.x * scale.x), static_cast<u32>(size.y * scale.y)};
    if (pRenderTarget->GetSize() != neededSize)
    {
        pRenderTarget->Resize(neededSize);
    }

    ImGui::Image(Util::ImageToID(pRenderTarget->GetColorImage()), size);
}

void ViewportWidget::PostBuild()
{
    ImGui::PopStyleVar(1);
}

}

