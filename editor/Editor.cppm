// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "shaders/TestCubeDrawParams.h"

#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/gtc/matrix_transform.hpp"

#include "EASTL/array.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"
#include "EASTL/span.h"

export module Editor;
import CorvoriumEngine;
import UI;
import Primitives;
import ImportGLTF;
import ImportImage;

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
        Rendering::ShaderProgramHandle Program{};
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
    CRVM_ASSERT(optWindow);
    MainWindow = optWindow.value();
    UISystem->InitializeWindow(MainWindow);

    MainRenderTarget = ClientEngine.Render().CreateRenderTarget();

    auto* windowUi = UISystem->GetWindowUI(MainWindow);
    MainViewport = windowUi->AddWidget<UI::ViewportWidget>(&MainRenderTarget);

    auto* renderCore = ClientEngine.Render().GetCore();

    auto programRes = renderCore->ShaderProgramCreateFromFile("Test3");
    CRVM_ASSERT(programRes);
    TestData.Program = eastl::move(programRes.value());

    auto resolveRes = ClientEngine.VFS().ResolveVirtualPath("models://TestCube.glb");
    CRVM_ASSERT(resolveRes);

    auto assetRes = Import::GLTFImporter::Import(resolveRes.value());
    CRVM_ASSERT(assetRes);

    Rendering::ArrayCreateParams arrayCreate{};
    arrayCreate.Count = Rendering::kMaxFramesInFlight;
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.FrameDatas = ClientEngine.Render().CreateArray<Shader::FrameData, Rendering::BufferType::HostVisible>(arrayCreate);

    arrayCreate.Count = 1;
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.DrawParams = ClientEngine.Render().CreateArray<Shader::TestCubeDrawParams, Rendering::BufferType::GPU>(arrayCreate);

    const Import::ImportedAsset& asset = assetRes.value();
    const Asset::Mesh<Import::MaterialIndex>& mesh = asset.Meshes[0];

    eastl::vector<Shader::ModelVertex> vertices{};
    vertices.resize(mesh.Vertices.size());
    eastl::transform(mesh.Vertices.cbegin(), mesh.Vertices.cend(), vertices.begin(), [](const Asset::Vertex& vertex) {
        return Shader::ModelVertex{.Position = vertex.Position, .UV = vertex.Uv0};
    });

    arrayCreate.Count = vertices.size();
    arrayCreate.Usage = Rendering::BufferUsage::ShaderResource;
    TestData.Vertices = ClientEngine.Render().CreateArray<Shader::ModelVertex, Rendering::BufferType::GPU>(arrayCreate);
    TestData.Vertices.Write({reinterpret_cast<Shader::ModelVertex*>(vertices.data()), vertices.size()},
                            0,
                            Rendering::BufferUploadMode::Immediate);

    arrayCreate.Count = mesh.Indices.size();
    arrayCreate.Usage = Rendering::BufferUsage::Index;
    TestData.Indices = ClientEngine.Render().CreateArray<u32, Rendering::BufferType::GPU>(arrayCreate);
    TestData.Indices.Write(mesh.Indices, 0, Rendering::BufferUploadMode::Immediate);

    const Asset::Texture& texture = asset.Textures[0];
    auto imgRes = renderCore->ImageCreate(Size2Du{texture.Size.X, texture.Size.Y},
                                          Rendering::Format::RGBA8_Srgb,
                                          Rendering::ImageUsageFlagBits::ShaderResource | Rendering::ImageUsageFlagBits::Upload);
    CRVM_ASSERT(imgRes);
    TestData.Texture = imgRes.value();

    Rendering::ImageUpload upload{};
    upload.Image = TestData.Texture;
    upload.Region = Rect2D{{0, 0}, {texture.Size.X, texture.Size.Y}};
    upload.Data = eastl::span{reinterpret_cast<const u8*>(texture.Buffer.data()), texture.Buffer.size() * sizeof(Asset::RGBA8)};
    upload.DataFormat = Rendering::Format::RGBA8_Srgb;
    upload.ImageRowLength = texture.Size.X;

    eastl::vector<Rendering::Status> result{1};
    Rendering::Status imgUploadRes = renderCore->ImageUploadBatchSync({&upload, 1}, result);
    CRVM_ASSERT(imgUploadRes);
    CRVM_ASSERT(result[0]);

    auto accessorRes = renderCore->CreateAccessorData(TestData.Texture, Rendering::SamplerPreset::NearestClamp);
    CRVM_ASSERT(accessorRes);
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
        CRVM_ASSERT(cbRes);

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

        static constexpr Rendering::RenderState kTestCubeState  {
            Rendering::PrimitiveType::TriangleList,
            Rendering::DepthTestType::Opaque,
            Rendering::ColorBlendType::Alpha,
            Rendering::CullMode::BackFace,
            Rendering::FillMode::Face
        };

        cb.SetRenderState(kTestCubeState);
        cb.BindShaderProgram(TestData.Program);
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
