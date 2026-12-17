// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "EASTL/unique_ptr.h"
export module Editor;
import CorvoriumEngine;
import UI;

namespace Corvorium::Editor {
export class EditorClient final : public Client {
public:
    explicit EditorClient(Engine& Engine);
    ~EditorClient() override = default;

    i32 Run() override;
    void Update(f32 DeltaTime) override;
    void Render() override;

private:
    Engine& ClientEngine;
    eastl::unique_ptr<UI::UISystem> UISystem{nullptr};
    Windowing::WindowId MainWindow{};
};

EditorClient::EditorClient(Engine& Engine)
    : ClientEngine{Engine}
    , UISystem{eastl::make_unique<UI::UISystem>()}
{
    UISystem->Initialize(&Engine.Events(), &Engine.Windows(), &Engine.Render());
    auto optWindow = Engine.Windows().NewWindow(1600, 900, "Corvorium Editor");
    CRVM_ASSERT(optWindow.has_value());
    MainWindow = optWindow.value();
    UISystem->InitializeWindow(MainWindow);
}

i32 EditorClient::Run()
{
    while (!ClientEngine.Windows().IsWindowClosed(MainWindow))
    {
        ClientEngine.Tick(*this);
    }
    return 0;
}

void EditorClient::Update(f32 DeltaTime)
{
    auto* uiSys = UISystem.get();
    ClientEngine.Input().Route(uiSys, [uiSys, DeltaTime]() {uiSys->NewFrame(DeltaTime);});
}
void EditorClient::Render()
{
    for (const auto id : ClientEngine.GetActiveWindows())
    {
        UISystem->Render(id);
    }
}

}

