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
    [[nodiscard]] virtual Status BeginFrame() = 0;
    [[nodiscard]] virtual Status BeginWindow(u16 Window) = 0;
    [[nodiscard]] virtual Result<CommandBuffer> AllocateCommandBuffer(Windowing::WindowId Window, i32 Priority) = 0;
    [[nodiscard]] virtual Status EndFrame() = 0;

    virtual void GetRenderTargetFormats(Format* Color, Format* Depth) const = 0;
    [[nodiscard]] virtual u32 GetCurrentFrame() const = 0;

    // Shaders
    [[nodiscard]] virtual Result<ShaderStageHandle> ShaderCreate(const eastl::string& File, const eastl::string& EntryPoint) = 0;
    virtual void ShaderDestroy(ShaderStageHandle Shader) = 0;

    [[nodiscard]] virtual Result<ShaderProgramHandle> ShaderProgramCreate(const ShaderProgramDesc& Desc) = 0;
    [[nodiscard]] virtual Result<ShaderProgramHandle> ShaderProgramCreateFromFile(const eastl::string& File) = 0;
    virtual void ShaderProgramDestroy(ShaderProgramHandle Program) = 0;

    // Images
    [[nodiscard]] virtual Result<ImageHandle> ImageCreate(Size2Du Size, Format Format, ImageUsageFlags Usage) = 0;
    [[nodiscard]] virtual Result<ImageHandle> ImageCreate(Size3Du Size, Format Format, ImageUsageFlags Usage) = 0;
    virtual void ImageDestroy(ImageHandle Image) = 0;
    virtual void ImageUploadBatch(eastl::span<const ImageUploadDesc> Uploads, eastl::vector<Status>& Results) = 0;

    [[nodiscard]] virtual Result<Shader::TextureAccessor> CreateAccessorData(ImageHandle Image, SamplerPreset Sampler) = 0;

    // Buffers
    [[nodiscard]] virtual Result<BufferHandle> BufferCreate(const BufferCreateParams& Params) = 0;
    [[nodiscard]] virtual Status BufferResize(BufferHandle Buffer, u64 NewSize, bool CopyContents = true) = 0;
    virtual void BufferDestroy(BufferHandle Buffer) = 0;

    [[nodiscard]] virtual Status BufferWrite(const BufferHandle& Buffer, ConstByteView Data, u64 Offset) = 0;
    [[nodiscard]] virtual Status BufferUpload(const BufferUploadDesc& Upload) = 0;
    [[nodiscard]] virtual Status BufferIsReady(BufferHandle Handle) = 0;
    [[nodiscard]] virtual Result<DeviceAddress> BufferGetDeviceAddress(BufferHandle Handle) = 0;
protected:
    friend class Renderer;
    [[nodiscard]] virtual bool Initialize(const RenderCreateParams& Params) = 0;
};
}
