// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "EASTL/algorithm.h"

module Rendering:BufferImpl;
import :Buffer;
import :RenderCore;

namespace Corvorium::Rendering {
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
}
