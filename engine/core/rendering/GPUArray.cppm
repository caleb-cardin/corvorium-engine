// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "shaders/SharedDef.h"
#include "EASTL/span.h"

export module Rendering:GPUArray;
import :Types;
import :Buffer;
namespace Corvorium::Rendering {
class IRenderCore;

template<typename T, BufferType Type>
class GPUArray {
    friend class Renderer;
public:
    GPUArray() = default;
    ~GPUArray();

    GPUArray(const GPUArray&) = delete;
    GPUArray& operator=(const GPUArray&) = delete;

    GPUArray(GPUArray&&) = default;
    GPUArray& operator=(GPUArray&&) = default;

    void Write(eastl::span<T> Src, u64 First, BufferUploadMode Mode);

    Shader::GPUPtr<T> Ptr(u64 Index);
    Shader::GPUSpan<T> Slice(u64 First, u64 Count);

private:
    Auto<IRenderCore*> Core{nullptr};
    Buffer<Type> Buffer{};
    u64 Count{0};
};

}

