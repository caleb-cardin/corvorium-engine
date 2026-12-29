// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/unique_ptr.h"
#include "shaders/SharedDef.hpp"
export module Rendering:CommandBuffer;
import :Types;
import :RenderTarget;
import Primitives;

namespace Corvorium::Rendering {
namespace Vulkan {
class VulkanCore;
}

struct CommandBufferImpl;

export class CRVM_API CommandBuffer {
public:
    CommandBuffer() = delete;
    CommandBuffer(const CommandBuffer&) = delete;
    CommandBuffer(CommandBuffer&&) noexcept;
    CommandBuffer& operator=(const CommandBuffer&) = delete;
    CommandBuffer& operator=(CommandBuffer&&) noexcept;
    ~CommandBuffer();

    [[nodiscard]] bool Begin() const;

    void BeginRendering(RenderBeginOp BeginOp) const;
    void BeginRendering(const RenderTarget& Target, RenderBeginOp BeginOp);

    void SetRenderState(const RenderState& NewState) const;

    void BindShaderProgram(ShaderProgramHandle Program);
    void BindIndexBuffer(BufferHandle IndexBuffer, IndexBufferType Type = IndexBufferType::U32, u64 Offset = 0) const;

    void PushData(Shader::GPUPtr<Shader::FrameData> Frame, Shader::GPUPtr<void> Draw) const;
    void PushDrawData(Shader::GPUPtr<void> Ptr) const;

    void ResetScissor() const;
    void SetScissor(Rect2D Scissor) const;

    void DrawIndexed(u32 Count, u32 First) const;
    void Draw(u32 Count) const;

    void EndRendering() const;
    void EndRendering(const RenderTarget& Target);
    [[nodiscard]] bool End();

private:
    friend class Vulkan::VulkanCore;
    eastl::unique_ptr<CommandBufferImpl> pImpl{nullptr};

    explicit CommandBuffer(eastl::unique_ptr<CommandBufferImpl>&& Impl);
};
}
