// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "shaders/SharedDef.h"

#include "EASTL/unique_ptr.h"
#include "EASTL/string.h"
#include "EASTL/span.h"
#include "EASTL/vector.h"
export module Rendering:RenderCore;
import WindowEvents;
import RenderingCommon;
import :Types;
import :CommandBuffer;

namespace Corvorium::Rendering {

export class IRenderCore {
public:
    virtual ~IRenderCore() = default;

    static eastl::unique_ptr<IRenderCore> Create(RenderingAPI Api);

    virtual bool OnWindowOpened(const Windowing::WindowOpenEvent& Event) = 0;
    virtual bool OnFramebufferResized(const Windowing::WindowFramebufferResizeEvent& Event) = 0;
    virtual bool OnWindowClosed(const Windowing::WindowCloseEvent& Event) = 0;

    // Rendering
    [[nodiscard]] virtual RenderResult BeginFrame() = 0;
    [[nodiscard]] virtual RenderResult BeginWindow(u16 Window) = 0;
    [[nodiscard]] virtual ResultValue<CommandBuffer> AllocateCommandBuffer(u16 Window, i32 Priority) = 0;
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
protected:
    friend class Renderer;
    [[nodiscard]] virtual bool Initialize(const RenderCreateParams& Params) = 0;
};
}
