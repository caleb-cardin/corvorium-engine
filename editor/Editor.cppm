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
    UI::WidgetID MainViewport{};
    Rendering::RenderTarget MainRenderTarget{};
    Rendering::PipelineHandle TrianglePipeline{};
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

    MainRenderTarget = ClientEngine.Render().CreateRenderTarget();

    auto* windowUi = UISystem->GetWindowUI(MainWindow);
    MainViewport = windowUi->AddWidget<UI::ViewportWidget>(&MainRenderTarget);

    auto* renderCore = ClientEngine.Render().GetCore();

    auto shaderRes = renderCore->ShaderCreate("Test");
    CRVM_ASSERT(shaderRes.has_value());

    Rendering::GraphicsPipelineCreateParams params{};
    params.Module = shaderRes.value();
    params.ColorBlend = Rendering::ColorBlendType::Alpha;
    params.DepthTest = Rendering::DepthTestType::Disabled;
    params.Primitive = Rendering::PrimitiveType::TriangleList;

    auto pipelineRes = renderCore->PipelineCreate(params);
    CRVM_ASSERT(pipelineRes.has_value());
    TrianglePipeline = eastl::move(pipelineRes.value());

    renderCore->ShaderDestroy(shaderRes.value());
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
    auto* renderCore = ClientEngine.Render().GetCore();

    if (ClientEngine.IsWindowActive(MainWindow))
    {
        auto cbRes = renderCore->AllocateCommandBuffer(MainWindow, 0);
        CRVM_ASSERT(cbRes.has_value());

        Rendering::CommandBuffer cb = eastl::move(cbRes.value());
        auto success = cb.Begin();
        CRVM_ASSERT(success);

        cb.BeginRendering(MainRenderTarget, Rendering::RenderBeginOp::Clear);

        cb.BindGraphicsPipeline(TrianglePipeline);
        cb.Draw(3);

        cb.EndRendering(MainRenderTarget);
        success = cb.End();
        CRVM_ASSERT(success);
    }

    for (const Windowing::WindowId id : ClientEngine.GetActiveWindows())
    {
        UISystem->Render(id);
    }
}

}

