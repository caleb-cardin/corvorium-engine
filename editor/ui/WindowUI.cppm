// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/array.h"

#include "imgui.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"
export module UI:WindowUI;
import :Types;
import :TestWidget;
import :WidgetInterfaces;
import Windowing;

namespace Corvorium::UI {
export class WindowUI {
    static constexpr u32 kMaxSplits{2};
public:
    WindowUI() = delete;

    void Build();

    template<WidgetType W, typename... Args> requires eastl::is_constructible_v<W, Args...>
    WidgetID AddWidget(Args&&... args);

private:
    enum class SplitRule : u8 {
        None, // Disallow splitting
        Vertical,
        Horizontal
    };

    struct DockRegion {
        ImGuiID FrameId{~0u};
        ImGuiID InnerId{~0u};
        // IMPL : Accepted widgets
        SplitRule Split{SplitRule::None};
    };

    friend class UISystem;

    ImGuiContext* pContext{nullptr};
    eastl::array<DockRegion, static_cast<u32>(RegionLocation::COUNT)> DockRegions{};

    eastl::vector<eastl::unique_ptr<WidgetBase>> Widgets{};

    ImGuiID MainFrame{~0u};
    Windowing::WindowId WindowId{};
    bool ShowDemo{false};

    explicit WindowUI(Windowing::WindowId Window, ImGuiContext* Context);

    bool LayoutNeedsBuild() const;
    void BuildLayout();

    DockRegion& GetRegion(const RegionLocation Loc) {return DockRegions[static_cast<u32>(Loc)];}
    const DockRegion& GetRegion(const RegionLocation Loc) const {return DockRegions[static_cast<u32>(Loc)];}

    void BuildMainMenuBar();
    void BuildRegions();
};

template<WidgetType W, typename ... Args> requires eastl::is_constructible_v<W, Args...>
WidgetID WindowUI::AddWidget(Args&&... args)
{
    auto up = eastl::make_unique<W>(eastl::forward<Args>(args)...);
    const auto& upWidget = Widgets.emplace_back(eastl::move(up));
    return upWidget->GetID();
}
}
