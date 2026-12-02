// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "shaders/SharedDef.h"

export module Rendering:Buffer;
import :Types;

namespace Corvorium::Rendering {
class IRenderCore;

template<BufferType Type>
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

    BufferRange GetRange(u64 Offset, u64 Size) const;
    u64 GetSizeBytes() const { return SizeBytes; };

    Shader::GPUPtr<void> Ptr(u64 Offset = 0);

private:
    Auto<IRenderCore*> Core{nullptr};
    BufferHandle Handle{};
    u64 SizeBytes{0};

    Buffer(IRenderCore* Core, BufferHandle Buffer);
};

export using GPUBuffer = Buffer<BufferType::GPU>;
export using GPUDynamicBuffer = Buffer<BufferType::Dynamic>;
export using GPUReadbackBuffer = Buffer<BufferType::Readback>;

}
