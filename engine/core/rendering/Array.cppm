// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "shaders/SharedDef.hpp"
#include "EASTL/span.h"

export module Rendering:Array;
import :Types;
import :Buffer;

namespace Corvorium::Rendering {
export template<typename T, BufferType Type>
class CRVM_API Array {
    friend class Renderer;

public:
    Array() = default;
    ~Array();

    Array(const Array&) = delete;
    Array& operator=(const Array&) = delete;

    Array(Array&& Other) noexcept;
    Array& operator=(Array&& Other) noexcept;

    void Reset();
    void Resize(u64 NewSize);
    BufferHandle GetHandle() const;

    void Write(eastl::span<const T> Src, u64 First, BufferUploadMode Mode);

    u64 GetSize() const { return Count; }

    Shader::GPUPtr<T> Ptr(u64 Index = 0);
    Shader::GPUSpan<T> Slice(u64 First, u64 Count);

private:
    friend class Renderer;
    using Inner = Buffer<Type>;
    Inner InnerBuffer{};
    u64 Count{0};
};

export template<typename T>
using GPUArray = Array<T, BufferType::GPU>;
export template<typename T>
using HostVisibleArray = Array<T, BufferType::HostVisible>;
export template<typename T>
using DynamicArray = Array<T, BufferType::Dynamic>;
export template<typename T>
using ReadbackArray = Array<T, BufferType::Readback>;

template<typename T, BufferType Type>
Array<T, Type>::~Array()
{
    Reset();
}

template<typename T, BufferType Type>
Array<T, Type>::Array(Array&& Other) noexcept
    : InnerBuffer{eastl::move(Other.InnerBuffer)}
    , Count{eastl::exchange(Other.Count, 0)}
{}

template<typename T, BufferType Type>
Array<T, Type>& Array<T, Type>::operator=(Array&& Other) noexcept
{
    if (this == &Other) return *this;

    InnerBuffer = eastl::move(Other.InnerBuffer);
    Count = eastl::exchange(Other.Count, 0);
    return *this;
}

template<typename T, BufferType Type>
void Array<T, Type>::Reset()
{
    InnerBuffer.Reset();
    Count = 0;
}

template<typename T, BufferType Type>
void Array<T, Type>::Resize(const u64 NewSize)
{
    InnerBuffer.Resize(NewSize * sizeof(T));
    Count = NewSize;
}

template<typename T, BufferType Type>
BufferHandle Array<T, Type>::GetHandle() const
{
    return InnerBuffer.GetHandle();
}

template<typename T, BufferType Type>
void Array<T, Type>::Write(const eastl::span<const T> Src, const u64 First, const BufferUploadMode Mode)
{
    const u64 sizeBytes = Src.size_bytes();
    const u64 offset = sizeof(T) * First;
    InnerBuffer.WriteRange(ConstByteView{reinterpret_cast<const u8*>(Src.data()), sizeBytes}, Mode, sizeBytes, offset);
}

template<typename T, BufferType Type>
Shader::GPUPtr<T> Array<T, Type>::Ptr(const u64 Index)
{
    const u64 byteOffset = sizeof(T) * Index;
    return InnerBuffer.Ptr(byteOffset).template TypeCast<T>();
}

template<typename T, BufferType Type>
Shader::GPUSpan<T> Array<T, Type>::Slice(u64 First, u64 Count) {}
}
