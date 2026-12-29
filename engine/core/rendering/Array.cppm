// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "shaders/SharedDef.hpp"
#include "EASTL/span.h"

export module Rendering:Array;
import :Types;
import :Buffer;

namespace Corvorium::Rendering {
export template<typename T, BufferType Buffer_t>
class CRVM_API ArrayBase {
public:
    using ElementT = T;
    using BufferT = Buffer_t;

    ArrayBase() = default;
    ~ArrayBase()
    {
        Reset();
    }

    ArrayBase(const ArrayBase&) = delete;
    ArrayBase& operator=(const ArrayBase&) = delete;

    ArrayBase(ArrayBase&& Other) noexcept
        : Buffer{eastl::move(Other.Buffer)}
        , Count{eastl::exchange(Other.Count, 0)}
    {}
    ArrayBase& operator=(ArrayBase&& Other) noexcept
    {
        if (this == &Other) return *this;

        Buffer = eastl::move(Other.Buffer);
        Count = eastl::exchange(Other.Count, 0);
        return *this;
    }

    void Reset()
    {
        Buffer.Reset();
        Count = 0;
    }

    void Resize(const u64 NewSize)
    {
        Buffer.Resize(NewSize * sizeof(T));
        Count = NewSize;
    }

    [[nodiscard]] BufferHandle GetHandle() const {return Buffer.GetHandle(); }

    void Upload(const eastl::span<const T> Src) requires BufferUploadType<Buffer_t>
    {
        Buffer.Upload({reinterpret_cast<const u8*>(Src.data()), Src.size_bytes()});
    }

    void Upload(const eastl::span<const T> Src, const u64 Offset) requires BufferUploadType<Buffer_t>
    {
        const u64 offsetBytes = sizeof(T) * Offset;
        Buffer.Upload({reinterpret_cast<const u8*>(Src.data()), Src.size_bytes()}, offsetBytes);
    }

    void Write(const eastl::span<const T> Src, const u64 Offset = 0) requires BufferWriteType<Buffer_t>
    {
        const u64 offset = sizeof(T) * Offset;
        Buffer.Write({reinterpret_cast<const u8*>(Src.data()), Src.size_bytes()}, offset);
    }

    [[nodiscard]] u64 GetSize() const { return Count; }

    Shader::GPUPtr<T> Ptr(const u64 Index = 0)
    {
        const u64 byteOffset = sizeof(T) * Index;
        return Buffer.Ptr(byteOffset).template TypeCast<T>();
    }

    Shader::GPUSpan<T> Slice(u64 First, u64 Count) {}

    [[nodiscard]] IRenderCore* GetCore() const {return Buffer.GetCore();}

private:
    friend class Renderer;
    Buffer_t Buffer{};
    u64 Count{0};
};

template<typename T>
concept ArrayType = eastl::is_same_v<ArrayBase<typename T::ElementT, typename T::BufferT>, T>;

export template<typename T> using GPUArray = ArrayBase<T, GPUBuffer>;
export template<typename T> using MappedArray = ArrayBase<T, MappedBuffer>;
export template<typename T> using ReadbackArray = ArrayBase<T, ReadbackBuffer>;

}
