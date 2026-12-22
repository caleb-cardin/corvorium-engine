// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "shaders/SharedDef.hpp"

#include "EASTL/unique_ptr.h"
#include "EASTL/span.h"
#include "EASTL/string.h"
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
    [[nodiscard]] virtual ResultValue<CommandBuffer> AllocateCommandBuffer(Windowing::WindowId Window, i32 Priority) = 0;
    [[nodiscard]] virtual RenderResult EndFrame() = 0;

    virtual void GetRenderTargetFormats(Format* Color, Format* Depth) const = 0;
    [[nodiscard]] virtual u32 GetCurrentFrame() const = 0;

    // Shaders
    [[nodiscard]] virtual ResultValue<ShaderHandle> ShaderCreate(const eastl::string& Name) = 0;
    virtual void ShaderDestroy(ShaderHandle Shader) = 0;

    // Pipelines
    [[nodiscard]] virtual ResultValue<PipelineHandle> PipelineCreate(const GraphicsPipelineCreateParams& Params) = 0;

    // Images
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size2Du Size, Format Format, ImageUsageFlags Usage) = 0;
    [[nodiscard]] virtual ResultValue<ImageHandle> ImageCreate(Size3Du Size, Format Format, ImageUsageFlags Usage) = 0;
    virtual void ImageDestroy(ImageHandle Image) = 0;

    [[nodiscard]] virtual RenderResult ImageUploadBatchSync(eastl::span<ImageUpload> Uploads, eastl::vector<RenderResult>& Results) = 0;
    [[nodiscard]] virtual ResultValue<Shader::TextureAccessor> CreateAccessorData(ImageHandle Image, SamplerPreset Sampler) = 0;

    // Buffers
    [[nodiscard]] virtual ResultValue<BufferHandle> BufferCreate(const BufferCreateParams& Params) = 0;
    virtual void BufferDestroy(BufferHandle Buffer) = 0;

    [[nodiscard]] virtual RenderResult BufferWriteRange(const BufferRange& Range, ByteView Data, BufferUploadMode Mode) = 0;
    [[nodiscard]] virtual RenderResult BufferIsReady(BufferHandle Handle) = 0;
    [[nodiscard]] virtual ResultValue<DeviceAddress> BufferGetDeviceAddress(BufferHandle Handle) = 0;
protected:
    friend class Renderer;
    [[nodiscard]] virtual bool Initialize(const RenderCreateParams& Params) = 0;
};
}
