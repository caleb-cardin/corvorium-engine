// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "shaders/SharedDef.hpp"

#include "EASTL/algorithm.h"

export module Rendering:Buffer;
import :Types;
import :RenderCore;

namespace Corvorium::Rendering {
export template<BufferType Type>
class CRVM_API Buffer {
    friend class Renderer;
public:
    static constexpr bool WriteAllowed = (Type == BufferType::GPU || Type == BufferType::HostVisible || Type == BufferType::Dynamic);
    static constexpr bool ReadAllowed = (Type == BufferType::Readback || Type == BufferType::HostVisible || Type == BufferType::Dynamic);

    Buffer() = default;
    ~Buffer();

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    Buffer(Buffer&& Other) noexcept;
    Buffer& operator=(Buffer&& Other) noexcept;

    void Reset();
    void Resize(u64 NewSize);
    BufferHandle GetHandle() const;

    void Write(ByteView Data, BufferUploadMode Mode) requires WriteAllowed;
    void WriteRange(ByteView Data, BufferUploadMode Mode, u64 Size, u64 Offset = 0) requires WriteAllowed;
    void Read(ByteView Data) requires ReadAllowed;
    void ReadRange(BufferRange Range, ByteView Data) requires ReadAllowed;

    [[nodiscard]] BufferRange GetRange(u64 Offset, u64 Size) const;
    [[nodiscard]] u64 GetSizeBytes() const { return SizeBytes; };

    Shader::GPUPtr<void> Ptr(u64 Offset = 0);

private:
    friend class Renderer;
    Auto<IRenderCore*> Core{nullptr};
    BufferHandle Handle{};
    BufferUsage Usage{};
    u64 SizeBytes{0};
};

export using GPUBuffer = Buffer<BufferType::GPU>;
export using HostVisibleBuffer = Buffer<BufferType::HostVisible>;
export using DynamicBuffer = Buffer<BufferType::Dynamic>;
export using ReadbackBuffer = Buffer<BufferType::Readback>;

template<BufferType Type>
Buffer<Type>::~Buffer()
{
    Reset();
}

template<BufferType Type>
Buffer<Type>::Buffer(Buffer&& Other) noexcept
    : Core{eastl::move(Other.Core)}
    , Handle{eastl::exchange(Other.Handle, {})}
    , Usage{eastl::exchange(Other.Usage, {})}
    , SizeBytes{eastl::exchange(Other.SizeBytes, 0)}
{}

template<BufferType Type>
Buffer<Type>& Buffer<Type>::operator=(Buffer&& Other) noexcept
{
    if (this == &Other) return *this;

    Reset();

    Core = eastl::move(Other.Core);
    Handle = eastl::exchange(Other.Handle, {});
    Usage = eastl::exchange(Other.Usage, {});
    SizeBytes = eastl::exchange(Other.SizeBytes, 0);
    return *this;
}

template<BufferType Type>
void Buffer<Type>::Reset()
{
    if (Core)
    {
        Core->BufferDestroy(Handle);
        Handle = {};
        SizeBytes = 0;
    }
}

template<BufferType Type>
void Buffer<Type>::Resize(const u64 NewSize)
{
    // TODO: Check that resizing a dynamic buffer like this doesnt destroy last frame's copy before its done being used.
    if (NewSize <= SizeBytes) return;
    Core->BufferDestroy(Handle);
    Handle = {};
    const auto result = Core->BufferCreate(BufferCreateParams{
        .Usage = Usage,
        .Access = Type,
        .SizeBytes = NewSize,
        .DebugName = nullptr // TODO: Theres a better way to handle resizing which preserves this
    });
    CRVM_ASSERT(result.has_value());
    Handle = result.value();
    SizeBytes = NewSize;
}

template<BufferType Type>
BufferHandle Buffer<Type>::GetHandle() const
{
    return Handle;
}

template<BufferType Type>
void Buffer<Type>::Write(const ByteView Data, const BufferUploadMode Mode) requires WriteAllowed
{
    CRVM_ASSERT(Core);
    const auto res = Core->BufferWriteRange({.Handle = Handle, .Offset = 0, .Size = eastl::min(SizeBytes, Data.size())}, Data, Mode);
    CRVM_ASSERT(res == RenderResult::Success);
}

template<BufferType Type>
void Buffer<Type>::WriteRange(const ByteView Data, const BufferUploadMode Mode, const u64 Size, const u64 Offset) requires WriteAllowed
{
    CRVM_ASSERT(Core);
    const auto res = Core->BufferWriteRange({.Handle = Handle, .Offset = Offset, .Size = Size}, Data, Mode);
    CRVM_ASSERT(res == RenderResult::Success);
}

template<BufferType Type>
void Buffer<Type>::Read(ByteView Data) requires ReadAllowed {}

template<BufferType Type>
void Buffer<Type>::ReadRange(BufferRange Range, ByteView Data) requires ReadAllowed {}

template<BufferType Type>
BufferRange Buffer<Type>::GetRange(const u64 Offset, const u64 Size) const
{
    CRVM_ASSERT(Offset + Size <= SizeBytes);
    return {.Handle = Handle, .Offset = Offset, .Size = Size};
}

template<BufferType Type>
Shader::GPUPtr<void> Buffer<Type>::Ptr(const u64 Offset)
{
    auto res = Core->BufferGetDeviceAddress(Handle);
    if (!res.has_value()) return {};
    return Shader::GPUPtr<void>{res.value() + Offset};
}


template class Buffer<BufferType::GPU>;
export using GPUBuffer = Buffer<BufferType::GPU>;
template class Buffer<BufferType::Dynamic>;
export using GPUDynamicBuffer = Buffer<BufferType::Dynamic>;
template class Buffer<BufferType::Readback>;
export using GPUReadbackBuffer = Buffer<BufferType::Readback>;
}
