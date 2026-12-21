// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "imgui.h"
#include "EASTL/string.h"
export module UI:TestWidget;
import :WidgetBase;

import std;
namespace Corvorium::UI {

export class TestWidget final : public WidgetBase {
public:
    TestWidget();
    explicit TestWidget(RegionLocation InitialLocation);


protected:
    static constexpr auto kDefaultRegion{RegionLocation::Right};

    void BuildContent() override;

};

TestWidget::TestWidget()
{
    StringId = std::format("TestWidget###{}", Id).c_str();
    LastDockedRegion = kDefaultRegion;
}

TestWidget::TestWidget(const RegionLocation InitialLocation)
{
    StringId = std::format("TestWidget###{}", Id).c_str();
    LastDockedRegion = InitialLocation;
}

void TestWidget::BuildContent()
{
    ImGui::Text("Test Widget");
}
}

