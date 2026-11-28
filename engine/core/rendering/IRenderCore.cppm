// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "shaders/shared/SharedDef.slangh"

#include "EASTL/unique_ptr.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/vector.h"
export module Rendering:RenderCore;
import OS;
import Event;
import RenderingCommon;
import :Types;
import :CommandBuffer;

namespace Corvorium::Rendering {
export enum class RenderingAPI : u8 {
    Auto,
    Vulkan,
    DX12
};

export struct RenderCoreCreateParams {
    Event::GlobalEventBus* EventHandler;
    OS::Window* MainWindow;
    FileSystem::IFileProvider* FileProvider;
    eastl::vector<eastl::string> ShaderIncludePaths;
};

export class IRenderCore {
public:
    virtual ~IRenderCore() = default;

    static eastl::unique_ptr<IRenderCore> CreateRenderCore(RenderingAPI Api);

    [[nodiscard]] virtual RenderError InitializeWindow(OS::Window* Window) = 0;

    [[nodiscard]] virtual RenderError Initialize(const RenderCoreCreateParams& Params) = 0;
    [[nodiscard]] virtual bool IsInitialized() const = 0;

    // Rendering
    [[nodiscard]] virtual RenderError BeginFrame(OS::WindowHandle Window) = 0;
    [[nodiscard]] virtual ResultValue<CommandBuffer> AllocateCommandBuffer(OS::WindowHandle Window, i32 Priority) = 0;
    [[nodiscard]] virtual RenderError EndFrame(OS::WindowHandle Window) = 0;

    // Shaders
    [[nodiscard]] virtual ResultValue<ShaderHandle> ShaderCreate(const eastl::string& Name) = 0;

    // Pipelines
    [[nodiscard]] virtual ResultValue<PipelineHandle> PipelineCreate(const GraphicsPipelineCreateParams& Params) = 0;

    // Images
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size2D Size, Format Format, ImageUsageFlags Usage) = 0;
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size3D Size, Format Format, ImageUsageFlags Usage) = 0;
    virtual void ImageDestroy(ImageHandle Image) = 0;

    [[nodiscard]] virtual RenderError ImageFillFromMemorySync(ImageHandle Image, ByteView Data, Format DataFormat) = 0;
    [[nodiscard]] virtual ResultValue<Shader::TextureAccessor> CreateAccessorData(ImageHandle Image, SamplerPreset Sampler) = 0;

    virtual void TEST_Test2ShaderInfo(ImageHandle Image, SamplerPreset Sampler) = 0;

};
}
