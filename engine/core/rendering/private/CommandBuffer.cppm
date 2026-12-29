// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/variant.h"
module Rendering:CommandBufferImpl;
import :CommandBuffer;
import :VulkanCommandBuffer;

#define CB_CALL(_fn, ...) eastl::visit([&](auto& Cb) { Cb._fn(__VA_ARGS__); }, pImpl->CmdBuf)
#define CB_CALL_RET(_fn, ...) eastl::visit([&](auto& Cb) { return Cb._fn(__VA_ARGS__); }, pImpl->CmdBuf)

namespace Corvorium::Rendering {
struct CommandBufferImpl {
    explicit CommandBufferImpl(Vulkan::VulkanCommandBuffer&& VkCb)
        : CmdBuf{eastl::move(VkCb)}
    {}

    ~CommandBufferImpl() = default;

    eastl::variant<Vulkan::VulkanCommandBuffer> CmdBuf;
};


CommandBuffer::CommandBuffer(CommandBuffer&&) noexcept = default;
CommandBuffer& CommandBuffer::operator=(CommandBuffer&&) noexcept = default;

CommandBuffer::~CommandBuffer() = default;

CommandBuffer::CommandBuffer(eastl::unique_ptr<CommandBufferImpl>&& Impl)
    : pImpl{eastl::move(Impl)} {}

bool CommandBuffer::Begin() const
{
    return CB_CALL_RET(Begin);
}

void CommandBuffer::BeginRendering(RenderBeginOp BeginOp) const
{
    CB_CALL(BeginRendering, BeginOp);
}

void CommandBuffer::BeginRendering(const RenderTarget& Target, const RenderBeginOp BeginOp)
{
    CB_CALL(BeginRendering, Target, BeginOp);
}

void CommandBuffer::SetRenderState(const RenderState& NewState) const
{
    CB_CALL(SetRenderState, NewState);
}

void CommandBuffer::BindShaderProgram(const ShaderProgramHandle Program)
{
    CB_CALL(BindShaderProgram, Program);
}

void CommandBuffer::BindIndexBuffer(BufferHandle IndexBuffer, const IndexBufferType Type, u64 Offset) const
{
    CB_CALL(BindIndexBuffer, IndexBuffer, Type, Offset);
}

void CommandBuffer::PushData(Shader::GPUPtr<Shader::FrameData> Frame, Shader::GPUPtr<void> Draw) const
{
    CB_CALL(PushData, Frame, Draw);
}

void CommandBuffer::PushDrawData(Shader::GPUPtr<void> Ptr) const
{
    CB_CALL(PushDrawData, Ptr);
}

void CommandBuffer::ResetScissor() const
{
    CB_CALL(ResetScissor);
}

void CommandBuffer::SetScissor(Rect2D Scissor) const
{
    CB_CALL(SetScissor, Scissor);
}

void CommandBuffer::DrawIndexed(u32 Count, u32 First) const
{
    CB_CALL(DrawIndexed, Count, First);
}

void CommandBuffer::Draw(const u32 Count) const
{
    CB_CALL(Draw, Count);
}

void CommandBuffer::EndRendering() const
{
    CB_CALL(EndRendering);
}

void CommandBuffer::EndRendering(const RenderTarget& Target)
{
    CB_CALL(EndRendering, Target);
}

bool CommandBuffer::End()
{
    return CB_CALL_RET(End);
}
}
