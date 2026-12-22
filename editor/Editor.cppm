// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "EASTL/array.h"

#include "shaders/TestCubeDrawParams.h"

#include "glm/gtc/matrix_transform.hpp"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

export module Editor;
import CorvoriumEngine;
import UI;
import Primitives;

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

    struct TestCubeData {
        Rendering::Array<Shader::FrameData, Rendering::BufferType::HostVisible> FrameDatas{};
        Rendering::Array<Shader::TestCubeDrawParams, Rendering::BufferType::GPU> DrawParams{};
        Rendering::PipelineHandle Pipeline{};
        Rendering::Array<Shader::ModelVertex, Rendering::BufferType::GPU> Vertices{};
        Rendering::Array<u32, Rendering::BufferType::GPU> Indices{};
        Rendering::ImageHandle Texture{};
        Shader::TextureAccessor Accessor{};
        f32 SpinAngle{0.f};
    } TestData{};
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

    auto shaderRes = renderCore->ShaderCreate("Test3");
    CRVM_ASSERT(shaderRes.has_value());

    Rendering::GraphicsPipelineCreateParams params{};
    params.Module = shaderRes.value();
    params.ColorBlend = Rendering::ColorBlendType::Alpha;
    params.DepthTest = Rendering::DepthTestType::Opaque;
    params.Primitive = Rendering::PrimitiveType::TriangleList;

    auto pipelineRes = renderCore->PipelineCreate(params);
    CRVM_ASSERT(pipelineRes.has_value());
    TestData.Pipeline = eastl::move(pipelineRes.value());

    renderCore->ShaderDestroy(shaderRes.value());

    auto resolveRes = ClientEngine.VFS().ResolveVirtualPath("models://TestCube.glb");
    CRVM_ASSERT(resolveRes.has_value());

    eastl::vector<IO::Vertex> vertices{};
    eastl::vector<u32> indices{};
    IO::ImageData img{};
    bool success = IO::GLTF::LoadSingleMesh(resolveRes.value(), vertices, indices, img);
    CRVM_ASSERT(success);

    Rendering::ArrayCreateParams arrayCreate{};
    arrayCreate.Count = Rendering::kMaxFramesInFlight;
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.FrameDatas = ClientEngine.Render().CreateArray<Shader::FrameData, Rendering::BufferType::HostVisible>(arrayCreate);

    arrayCreate.Count = 1;
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.DrawParams = ClientEngine.Render().CreateArray<Shader::TestCubeDrawParams, Rendering::BufferType::GPU>(arrayCreate);

    // FIXME - Loading as IO::Vertex and reinterpreting to Shader::ModelVertex is weak. A shared loaded vertex definition -> shader-specific is
    //   the better call here.
    arrayCreate.Count = vertices.size();
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.Vertices = ClientEngine.Render().CreateArray<Shader::ModelVertex, Rendering::BufferType::GPU>(arrayCreate);
    TestData.Vertices.Write({reinterpret_cast<Shader::ModelVertex*>(vertices.data()), vertices.size()},
                            0,
                            Rendering::BufferUploadMode::Immediate);

    arrayCreate.Count = indices.size();
    arrayCreate.Usage = Rendering::BufferUsage::Index;
    TestData.Indices = ClientEngine.Render().CreateArray<u32, Rendering::BufferType::GPU>(arrayCreate);
    TestData.Indices.Write(indices, 0, Rendering::BufferUploadMode::Immediate);

    auto imgRes = renderCore->ImageCreate(Size2Du{img.Width, img.Height},
                                          Rendering::Format::RGBA8_Srgb,
                                          Rendering::ImageUsageFlagBits::ShaderResource | Rendering::ImageUsageFlagBits::Upload);
    CRVM_ASSERT(imgRes.has_value());
    TestData.Texture = imgRes.value();

    Rendering::ImageUpload upload{};
    upload.Image = TestData.Texture;
    upload.Region = Rect2D{{0, 0}, {img.Width, img.Height}};
    upload.Data = img.Data;
    upload.DataFormat = Rendering::Format::RGBA8_Srgb;
    upload.ImageRowLength = img.Width;

    eastl::vector<Rendering::RenderResult> result{1};
    Rendering::RenderResult imgUploadRes = renderCore->ImageUploadBatchSync({&upload, 1}, result);
    CRVM_ASSERT(imgUploadRes == Rendering::RenderResult::Success);
    CRVM_ASSERT(result[0] == Rendering::RenderResult::Success);

    auto accessorRes = renderCore->CreateAccessorData(TestData.Texture, Rendering::SamplerPreset::NearestClamp);
    CRVM_ASSERT(accessorRes.has_value());
    TestData.Accessor = accessorRes.value();

    Shader::TestCubeDrawParams drawParams{};
    drawParams.VertexBuffer = TestData.Vertices.Ptr();
    drawParams.ColorTexture = TestData.Accessor;
    drawParams.Translation = {0.f, 0.f, 0.f};
    TestData.DrawParams.Write({&drawParams, 1}, 0, Rendering::BufferUploadMode::Immediate);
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
    ClientEngine.Input().Route(uiSys, [uiSys, DeltaTime]() { uiSys->NewFrame(DeltaTime); });
    TestData.SpinAngle += glm::radians(45.f) * DeltaTime;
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

        const Size2Du size = MainRenderTarget.GetSize();
        const f32 aspect = size.X > 0 && size.Y > 0 ? static_cast<f32>(size.X) / static_cast<f32>(size.Y) : 1.f;

        const u32 current = renderCore->GetCurrentFrame();
        Shader::FrameData fd{};
        auto perspective = glm::perspective(glm::radians(90.f), aspect, 0.1f, 1000.f);
        perspective[1][1] *= -1.f;
        fd.ViewPerspective = perspective * glm::lookAt(
                           glm::vec3{2.f, 2.f, 2.f},
                           glm::vec3{0.f, 0.f, 0.f},
                           glm::vec3{0.f, 1.f, 0.f}) * glm::rotate(glm::mat4{1.f}, TestData.SpinAngle, glm::vec3{0.f, 1.f, 0.f});
        TestData.FrameDatas.Write({&fd, 1}, current, Rendering::BufferUploadMode::Immediate);

        cb.BeginRendering(MainRenderTarget, Rendering::RenderBeginOp::Clear);

        cb.BindGraphicsPipeline(TestData.Pipeline);
        cb.BindIndexBuffer(TestData.Indices.GetHandle());

        cb.PushData(TestData.FrameDatas.Ptr(current), TestData.DrawParams.Ptr().VoidCast());

        cb.DrawIndexed(TestData.Indices.GetSize(), 0);

        cb.EndRendering(MainRenderTarget);
        success = cb.End();
        CRVM_ASSERT(success);
    }

    for (const Windowing::WindowId id: ClientEngine.GetActiveWindows())
    {
        UISystem->Render(id);
    }
}
}
