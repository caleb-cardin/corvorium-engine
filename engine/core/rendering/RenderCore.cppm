// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "shaders/SharedDef.h"

#include "EASTL/unique_ptr.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/vector.h"
export module Rendering:RenderCore;
import OS;
import RenderingCommon;
import :Types;
import :CommandBuffer;

namespace Corvorium::Rendering {

export class IRenderCore {
public:
    virtual ~IRenderCore() = default;

    static eastl::unique_ptr<IRenderCore> Create(RenderingAPI Api);

    [[nodiscard]] virtual bool Initialize(const RenderCreateParams& Params) = 0;

    [[nodiscard]] virtual RenderResult InitializeWindow(OS::Window* Window) = 0;
    virtual bool OnFramebufferResized(const OS::WindowFramebufferResizeEvent& Event) = 0;
    virtual bool OnWindowClosed(const OS::WindowCloseEvent& Event) = 0;

    // Rendering
    [[nodiscard]] virtual RenderResult BeginFrame() = 0;
    [[nodiscard]] virtual RenderResult BeginWindow(OS::WindowHandle Window) = 0;
    [[nodiscard]] virtual ResultValue<CommandBuffer> AllocateCommandBuffer(OS::WindowHandle Window, i32 Priority) = 0;
    [[nodiscard]] virtual RenderResult EndFrame() = 0;

    // Shaders
    [[nodiscard]] virtual ResultValue<ShaderHandle> ShaderCreate(const eastl::string& Name) = 0;

    // Pipelines
    [[nodiscard]] virtual ResultValue<PipelineHandle> PipelineCreate(const GraphicsPipelineCreateParams& Params) = 0;

    // Images
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size2D Size, Format Format, ImageUsageFlags Usage) = 0;
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size3D Size, Format Format, ImageUsageFlags Usage) = 0;
    virtual void ImageDestroy(ImageHandle Image) = 0;

    [[nodiscard]] virtual RenderResult ImageFillFromMemorySync(ImageHandle Image, ByteView Data, Format DataFormat) = 0;
    [[nodiscard]] virtual ResultValue<Shader::TextureAccessor> CreateAccessorData(ImageHandle Image, SamplerPreset Sampler) = 0;

    // Buffers
    [[nodiscard]] virtual ResultValue<BufferHandle> BufferCreate(const BufferCreateParams& Params) = 0;
    [[nodiscard]] virtual void BufferDestroy(BufferHandle Buffer) = 0;

    [[nodiscard]] virtual RenderResult BufferWriteRange(const BufferRange& Range, void* Data, BufferUploadMode Mode) = 0;
    [[nodiscard]] virtual RenderResult BufferIsReady(BufferHandle Handle) = 0;

};
}
