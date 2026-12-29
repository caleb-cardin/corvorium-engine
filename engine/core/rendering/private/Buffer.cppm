// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Logging.hpp"
#include "EASTL/algorithm.h"

module Rendering:BufferImpl;
import :Buffer;
import Logging;
namespace Corvorium::Rendering {

BufferBase::~BufferBase()
{
    Reset();
}

BufferBase::BufferBase(BufferBase&& Other) noexcept
    : Core{eastl::move(Other.Core)}
    , Handle{eastl::exchange(Other.Handle, {})}
    , Usage{eastl::exchange(Other.Usage, {})}
    , SizeBytes{eastl::exchange(Other.SizeBytes, 0)}
{}

BufferBase& BufferBase::operator=(BufferBase&& Other) noexcept
{
    if (this == &Other) return *this;

    Reset();

    Core = eastl::move(Other.Core);
    Handle = eastl::exchange(Other.Handle, {});
    Usage = eastl::exchange(Other.Usage, {});
    SizeBytes = eastl::exchange(Other.SizeBytes, 0);
    return *this;
}

void BufferBase::Reset()
{
    if (Core)
    {
        Core->BufferDestroy(Handle);
        Handle = {};
        SizeBytes = 0;
    }
}

void BufferBase::Resize(const u64 NewSize, const bool CopyContents)
{
    if (NewSize <= SizeBytes) return;
    if (!Handle) return;
    auto status = Core->BufferResize(Handle, NewSize, CopyContents);
    if (!status) CRVM_LOG(RenderLogger, kError, "Error resizing buffer: {}", ToString(status.error()));
    SizeBytes = NewSize;
}

Shader::GPUPtr<void> BufferBase::Ptr(const u64 Offset)
{
    if (!Handle) return {};
    const auto res = Core->BufferGetDeviceAddress(Handle);
    if (!res) return {};
    return Shader::GPUPtr<void>{res.value() + Offset};
}

void GPUBuffer::Upload(const ConstByteView Data, const u64 Offset)
{
    auto status = Core->BufferUpload(BufferUploadDesc{Handle, Data, Offset});
    if (!status) CRVM_LOG(RenderLogger, kError, "Error uploading to buffer: {}", ToString(status.error()));
}

void MappedBuffer::Write(const ConstByteView Data, const u64 Offset)
{
    auto status = Core->BufferWrite(Handle, Data, Offset);
    if (!status) CRVM_LOG(RenderLogger, kError, "Error writing to buffer: {}", ToString(status.error()));
}

void ReadbackBuffer::Read(const ByteView Data, const u64 Offset)
{
}

}
