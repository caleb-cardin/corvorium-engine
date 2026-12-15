// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "shaders/SharedDef.h"

#include "EASTL/algorithm.h"

export module Rendering:Buffer;
import :Types;
import :RenderCore;

namespace Corvorium::Rendering {

export template<BufferType Type>
class CRVM_API Buffer {
    friend class Renderer;
public:
    static constexpr bool WriteAllowed = (Type == BufferType::GPU || Type == BufferType::Dynamic);
    static constexpr bool ReadAllowed = (Type == BufferType::Readback || Type == BufferType::Dynamic);

    Buffer() = default;
    ~Buffer();

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    Buffer(Buffer&&) = default;
    Buffer& operator=(Buffer&&) = default;

    void Write(ByteView Data, BufferUploadMode Mode) requires WriteAllowed;
    void WriteRange(BufferRange Range, ByteView Data, BufferUploadMode Mode) requires WriteAllowed;
    void Read(ByteView Data) requires ReadAllowed;
    void ReadRange(BufferRange Range, ByteView Data) requires ReadAllowed;

    [[nodiscard]] BufferRange GetRange(u64 Offset, u64 Size) const;
    [[nodiscard]] u64 GetSizeBytes() const { return SizeBytes; };

    Shader::GPUPtr<void> Ptr(u64 Offset = 0);

private:
    Auto<IRenderCore*> Core{nullptr};
    BufferHandle Handle{};
    u64 SizeBytes{0};

    Buffer(IRenderCore* InCore, BufferHandle Buffer);
};


template<BufferType Type>
Buffer<Type>::~Buffer()
{
    if (Core)
    {
        Core->BufferDestroy(Handle);
    }
}

template<BufferType Type>
void Buffer<Type>::Write(ByteView Data, BufferUploadMode Mode) requires WriteAllowed
{
    CRVM_ASSERT(Core);
    Core->BufferWriteRange({Handle, 0, eastl::min(SizeBytes, Data.size())}, Data.data(), Mode);
}

template<BufferType Type>
void Buffer<Type>::WriteRange(BufferRange Range, ByteView Data, BufferUploadMode Mode) requires WriteAllowed
{
    CRVM_ASSERT(Core);
    Core->BufferWriteRange(Range, Data.data(), Mode);
}

template<BufferType Type>
void Buffer<Type>::Read(ByteView Data) requires ReadAllowed {}

template<BufferType Type>
void Buffer<Type>::ReadRange(BufferRange Range, ByteView Data) requires ReadAllowed {}

template<BufferType Type>
BufferRange Buffer<Type>::GetRange(u64 Offset, u64 Size) const
{
    CRVM_ASSERT(Offset + Size <= SizeBytes);
    return {Handle, Offset, Size};
}

template<BufferType Type>
Shader::GPUPtr<void> Buffer<Type>::Ptr(u64 Offset)
{
    return Shader::GPUPtr<void>{0};
}

template<BufferType Type>
Buffer<Type>::Buffer(IRenderCore* InCore, BufferHandle Buffer)
    : Core{InCore}
, Handle{Buffer}
{}


template class Buffer<BufferType::GPU>;
export using GPUBuffer = Buffer<BufferType::GPU>;
template class Buffer<BufferType::Dynamic>;
export using GPUDynamicBuffer = Buffer<BufferType::Dynamic>;
template class Buffer<BufferType::Readback>;
export using GPUReadbackBuffer = Buffer<BufferType::Readback>;
}
