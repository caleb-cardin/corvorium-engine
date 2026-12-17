// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "imgui.h"
export module UI:WindowUI;

namespace Corvorium::UI {
export class CRVM_API WindowUI {
public:
    WindowUI() = delete;

    void Draw();

private:
    struct DockRegionIDs {
        ImGuiID Main{~0u};
        ImGuiID Left{~0u};
        ImGuiID Bottom{~0u};
        ImGuiID Center{~0u};
        ImGuiID Right{~0u};
    };

    friend class UISystem;

    ImGuiContext* pContext{nullptr};
    DockRegionIDs DockRegions{};

    explicit WindowUI(ImGuiContext* Context);
};
}
