// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "shaders/UIShaderDrawParams.slangh"

#include "imgui.h"
#include "imgui_internal.h"
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/algorithm.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector_map.h"
module UI:RenderBackend;
import Rendering;
import Windowing;
import Primitives;
import Logging;

namespace Corvorium::UI {
static_assert(sizeof(Shader::UIVertex) == sizeof(ImDrawVert));

static Log::Logger RenderBackendLogger{"RenderBackend"};

// ==================================================================
// RenderBackend
// ==================================================================

static constexpr ImTextureID ImageToID(const Rendering::ImageHandle Handle)
{
    return eastl::bit_cast<ImTextureID>(Handle);
}

static constexpr Rendering::ImageHandle IDToImage(const ImTextureID Id)
{
    return eastl::bit_cast<Rendering::ImageHandle>(Id);
}

struct RenderBackendData {
    ImGuiContext* Context{nullptr};
    Windowing::WindowId WindowId{static_cast<u8>(~0)};
    Rendering::DynamicArray<Shader::UIShaderDrawParams> DrawParams{};
    Rendering::DynamicArray<Shader::UIVertex> VertexArray{};
    Rendering::DynamicArray<ImDrawIdx> IndexArray{};
};

class RenderBackend {
    static constexpr u32 kDefaultParamCount = 250;

public:
    explicit RenderBackend(Rendering::Renderer* Renderer);
    ~RenderBackend();

    bool InitializeWindow(Windowing::WindowId Window, ImGuiContext* Context);
    void TeardownWindow(Windowing::WindowId Window);
    void Render();

private:
    using ContextMapType = eastl::vector_map<Windowing::WindowId, eastl::unique_ptr<RenderBackendData>>;
    Rendering::Renderer* pRenderer{nullptr};
    ContextMapType ContextMap{};
    Rendering::PipelineHandle UIPipeline{};

    void UpdateTextures(ImDrawData* DrawData);

    RenderBackendData* GetBackendData(const Windowing::WindowId Window)
    {
        if (!ContextMap.contains(Window)) return nullptr;
        return ContextMap.find(Window)->second.get();
    }
};

RenderBackend::RenderBackend(Rendering::Renderer* Renderer)
    : pRenderer{Renderer}
{
    auto* renderCore = pRenderer->GetCore();
    auto shaderRes = renderCore->ShaderCreate("ui/UIShader");
    CRVM_ASSERT(shaderRes.has_value());

    Rendering::GraphicsPipelineCreateParams params{};
    params.Module = shaderRes.value();
    params.ColorBlend = Rendering::ColorBlendType::Alpha;
    params.ColorBlend = Rendering::ColorBlendType::Alpha;
    params.DepthTest = Rendering::DepthTestType::Disabled;
    auto pipelineRes = renderCore->PipelineCreate(params);
    CRVM_ASSERT(pipelineRes.has_value());
    UIPipeline = pipelineRes.value();
}

RenderBackend::~RenderBackend()
{}

bool RenderBackend::InitializeWindow(const Windowing::WindowId Window, ImGuiContext* Context)
{
    if (ContextMap.contains(Window)) return true;

    auto [it, success] = ContextMap.insert(Window);
    CRVM_ASSERT(success);

    RenderBackendData bd{};
    bd.Context = Context;
    bd.WindowId = Window;

    Rendering::ArrayCreateParams params{};
    params.Usage = Rendering::BufferUsage::ShaderResource;
    params.Count = kDefaultParamCount * 2;
    params.DebugName = nullptr;

    bd.DrawParams = pRenderer->NewArray<Shader::UIShaderDrawParams, Rendering::BufferType::Dynamic>(params);

    it->second = eastl::make_unique<RenderBackendData>(eastl::move(bd));

    ImGuiIO& io = ImGui::GetIO(Context);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    return true;
}

void RenderBackend::TeardownWindow(const Windowing::WindowId Window)
{
    if (!ContextMap.contains(Window)) return;
    ImGuiContext* ctx = ContextMap.find(Window)->second.get()->Context;

    ImGui::SetCurrentContext(ctx);

    Rendering::IRenderCore* renderCore = pRenderer->GetCore();
    for (auto* texture : ImGui::GetPlatformIO().Textures)
    {
        renderCore->ImageDestroy(IDToImage(texture->GetTexID()));
        texture->SetStatus(ImTextureStatus_Destroyed);
        texture->SetTexID(ImTextureID_Invalid);
    }
    ContextMap.erase(Window);
}

void RenderBackend::Render()
{
    CRVM_ASSERT(pRenderer);

    for (const auto& kv: ContextMap)
    {
        RenderBackendData* bd = kv.second.get();
        ImGui::SetCurrentContext(bd->Context);
        ImGui::Render();

        ImDrawData* drawData = ImGui::GetDrawData();
        UpdateTextures(drawData);

        // Note: Adapted from imgui/backends/imgui_impl_vulkan.cpp

        if (drawData->TotalVtxCount == 0 || drawData->TotalIdxCount == 0) continue;

        // Index/Vertex Buffer setup
        if (bd->VertexArray.GetSize() == 0)
        {
            Rendering::ArrayCreateParams params{};
            params.Usage = Rendering::BufferUsage::ShaderResource;
            params.Count = drawData->TotalVtxCount;
            bd->VertexArray = pRenderer->NewArray<Shader::UIVertex, Rendering::BufferType::Dynamic>(params);
        }
        else if (bd->VertexArray.GetSize() < static_cast<u64>(drawData->TotalVtxCount))
        {
            bd->VertexArray.Resize(static_cast<u64>(drawData->TotalVtxCount));
        }

        if (bd->IndexArray.GetSize() == 0)
        {
            Rendering::ArrayCreateParams params{};
            params.Usage = Rendering::BufferUsage::Index;
            params.Count = drawData->TotalIdxCount;
            bd->IndexArray = pRenderer->NewArray<ImDrawIdx, Rendering::BufferType::Dynamic>(params);
        }
        else if (bd->IndexArray.GetSize() < static_cast<u64>(drawData->TotalIdxCount))
        {
            bd->IndexArray.Resize(drawData->TotalIdxCount);
        }

        u32 vertexWriteAt = 0;
        u32 indexWriteAt = 0;
        u32 drawParamCount = 0;
        for (const ImDrawList* list: drawData->CmdLists)
        {
            auto* pVertex = reinterpret_cast<Shader::UIVertex*>(list->VtxBuffer.Data);
            bd->VertexArray.Write(eastl::span{pVertex, static_cast<u32>(list->VtxBuffer.Size)},
                                  vertexWriteAt,
                                  Rendering::BufferUploadMode::Immediate);

            bd->IndexArray.Write(eastl::span{list->IdxBuffer.Data, static_cast<u32>(list->IdxBuffer.Size)},
                                 indexWriteAt,
                                 Rendering::BufferUploadMode::Immediate);

            vertexWriteAt += list->VtxBuffer.Size;
            indexWriteAt += list->IdxBuffer.Size;
            drawParamCount += list->CmdBuffer.Size;
        }

        bd->DrawParams.Resize(drawParamCount);

        // Record draw commands
        Rendering::IRenderCore* renderCore = pRenderer->GetCore();
        const auto fbSize = Size2Du{
            static_cast<u32>(drawData->DisplaySize.x * drawData->FramebufferScale.x + 0.5f),
            static_cast<u32>(drawData->DisplaySize.y * drawData->FramebufferScale.y + 0.5f)
        };
        const ImVec2 clipOffset = drawData->DisplayPos;
        const ImVec2 clipScale = drawData->FramebufferScale;

        auto cmdBufferRes = renderCore->AllocateCommandBuffer(bd->WindowId, 10'000);
        CRVM_ASSERT(cmdBufferRes.has_value());
        Rendering::CommandBuffer& cmdBuffer = cmdBufferRes.value();
        if (!cmdBuffer.Begin()) continue;
        cmdBuffer.BeginRendering(Rendering::RenderBeginOp::Load);

        cmdBuffer.BindGraphicsPipeline(UIPipeline);
        cmdBuffer.BindIndexBuffer(bd->IndexArray.GetHandle(), Rendering::IndexBufferType::u16);

        // Update transform
        const Size2Df scale{2.f / drawData->DisplaySize.x, 2.f / drawData->DisplaySize.y};
        const Size2Df translate{-1 - drawData->DisplayPos.x * scale.X, -1 - drawData->DisplayPos.y * scale.Y};

        eastl::vector<Shader::UIShaderDrawParams> drawParamArray{};
        drawParamArray.resize(drawParamCount);

        u32 vertexOffset = 0;
        u32 indexOffset = 0;
        u32 drawParamOffset = 0;
        for (const ImDrawList* list: drawData->CmdLists)
        {
            for (const ImDrawCmd& cmd: list->CmdBuffer)
            {
                auto& drawParams = drawParamArray[drawParamOffset];
                drawParams.uScale = {scale.X, scale.Y};
                drawParams.uTranslate = {translate.X, translate.Y};
                drawParams.VertexBuffer = bd->VertexArray.Ptr(vertexOffset + cmd.VtxOffset);
                auto accessorRes = renderCore->CreateAccessorData(IDToImage(cmd.GetTexID()), Rendering::SamplerPreset::LinearClamp);
                drawParams.Tex = accessorRes.value();

                cmdBuffer.PushDrawData(bd->DrawParams.Ptr(drawParamOffset).VoidCast());

                ImVec2 clipMin{(cmd.ClipRect.x - clipOffset.x) * clipScale.x, (cmd.ClipRect.y - clipOffset.y) * clipScale.y};
                ImVec2 clipMax{(cmd.ClipRect.z - clipOffset.x) * clipScale.x, (cmd.ClipRect.w - clipOffset.y) * clipScale.y};

                clipMin.x = eastl::max(clipMin.x, 0.f);
                clipMin.y = eastl::max(clipMin.y, 0.f);
                clipMax.x = eastl::min(clipMax.x, static_cast<f32>(fbSize.X));
                clipMax.y = eastl::min(clipMax.y, static_cast<f32>(fbSize.Y));
                if (clipMax.x <= clipMin.x || clipMax.y <= clipMin.y)
                    continue;

                Rect2D scissor{};
                scissor.Offset = {static_cast<i32>(clipMin.x), static_cast<i32>(clipMin.y)};
                scissor.Size = {static_cast<u32>(clipMax.x - clipMin.x), static_cast<u32>(clipMax.y - clipMin.y)};

                cmdBuffer.SetScissor(scissor);
                cmdBuffer.DrawIndexed(cmd.ElemCount, indexOffset + cmd.IdxOffset);
                drawParamOffset++;
            }
            vertexOffset += list->VtxBuffer.Size;
            indexOffset += list->IdxBuffer.Size;
        }
        cmdBuffer.ResetScissor();
        cmdBuffer.EndRendering();
        if (!cmdBuffer.End()) continue;
        bd->DrawParams.Write(drawParamArray, 0, Rendering::BufferUploadMode::Immediate);
    }
}

void RenderBackend::UpdateTextures(ImDrawData* DrawData)
{
    if (DrawData->Textures == nullptr) return;

    Rendering::IRenderCore* renderCore = pRenderer->GetCore();
    eastl::vector<Rendering::ImageUpload> uploads{};
    eastl::vector<ImTextureData*> checkDatas{};
    checkDatas.reserve(DrawData->Textures->Size);
    uploads.reserve(DrawData->Textures->Size);
    for (ImTextureData* texData: *DrawData->Textures)
    {
        if (texData->Status == ImTextureStatus_OK) continue;

        if (texData->Status == ImTextureStatus_WantCreate)
        {
            auto imgRes = renderCore->ImageCreate(Size2Du{static_cast<u32>(texData->Width), static_cast<u32>(texData->Height)},
                                                  Rendering::Format::RGBA8_Unorm,
                                                  Rendering::ImageUsageFlagBits::ShaderResource | Rendering::ImageUsageFlagBits::Upload);
            CRVM_ASSERT(imgRes.has_value());

            texData->SetTexID(ImageToID(imgRes.value()));
        }

        if (texData->Status == ImTextureStatus_WantCreate || texData->Status == ImTextureStatus_WantUpdates)
        {
            const i32 x = texData->Status == ImTextureStatus_WantCreate ? 0 : texData->UpdateRect.x;
            const i32 y = texData->Status == ImTextureStatus_WantCreate ? 0 : texData->UpdateRect.y;
            const u32 w = texData->Status == ImTextureStatus_WantCreate ? texData->Width : texData->UpdateRect.w;
            const u32 h = texData->Status == ImTextureStatus_WantCreate ? texData->Height : texData->UpdateRect.h;

            const Rendering::ImageHandle image = IDToImage(texData->GetTexID());

            Rendering::ImageUpload& upload = uploads.emplace_back();
            upload.Image = image;
            upload.Region = {.Offset{.X = x, .Y = y}, .Size{.X = w, .Y = h}};
            upload.Data = {texData->Pixels + y * texData->Width * texData->BytesPerPixel, h * texData->Width * texData->BytesPerPixel};
            upload.DataFormat = Rendering::Format::RGBA8_Unorm;
            upload.ImageRowLength = texData->Width;
            upload.DiscardContents = texData->Status == ImTextureStatus_WantCreate;

            checkDatas.emplace_back(texData);
        }
        if (texData->Status == ImTextureStatus_WantDestroy && texData->UnusedFrames >= Rendering::kMaxFramesInFlight)
        {
            const Rendering::ImageHandle image = eastl::bit_cast<Rendering::ImageHandle>(texData->GetTexID());
            renderCore->ImageDestroy(image);

            texData->SetStatus(ImTextureStatus_Destroyed);
            texData->SetTexID(ImTextureID_Invalid);
        }
    }

    eastl::vector<Rendering::RenderResult> results{};
    const Rendering::RenderResult result = renderCore->ImageUploadBatchSync(uploads, results);
    CRVM_ASSERT(result == Rendering::RenderResult::Success);

    CRVM_ASSERT(results.size() == checkDatas.size());
    for (u32 i = 0; auto* texData : checkDatas)
    {
        if (results[i++] == Rendering::RenderResult::Success) texData->SetStatus(ImTextureStatus_OK);
    }
}
}
