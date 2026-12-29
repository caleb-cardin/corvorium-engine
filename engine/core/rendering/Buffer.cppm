// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "shaders/SharedDef.hpp"

export module Rendering:Buffer;
import :Types;
import :RenderCore;

namespace Corvorium::Rendering {

export class CRVM_API BufferBase {
public:
    BufferBase(const BufferBase&) = delete;
    BufferBase& operator=(const BufferBase&) = delete;

    void Reset();
    void Resize(u64 NewSize, bool CopyContents = false);
    [[nodiscard]] BufferHandle GetHandle() const {return Handle;};
    [[nodiscard]] u64 GetSizeBytes() const { return SizeBytes; };
    Shader::GPUPtr<void> Ptr(u64 Offset = 0);

    [[nodiscard]] IRenderCore* GetCore() const {return Core;}

protected:
    BufferBase() = default;
    ~BufferBase();

    BufferBase(BufferBase&& Other) noexcept;
    BufferBase& operator=(BufferBase&& Other) noexcept;

    friend class Renderer;
    Auto<IRenderCore*> Core{nullptr};
    BufferHandle Handle{};
    BufferUsage Usage{};
    u64 SizeBytes{0};
};

export class CRVM_API GPUBuffer : public BufferBase {
public:
    GPUBuffer() = default;
    static constexpr auto kMemory = BufferMemory::GPU;
    void Upload(ConstByteView Data, u64 Offset = 0);
};

export class CRVM_API MappedBuffer : public BufferBase {
public:
    MappedBuffer() = default;
    static constexpr auto kMemory = BufferMemory::Mapped;
    void Write(ConstByteView Data, u64 Offset = 0);
};

export class CRVM_API ReadbackBuffer : public BufferBase {
public:
    ReadbackBuffer() = default;
    static constexpr auto kMemory = BufferMemory::Readback;
    void Read(ByteView Data, u64 Offset = 0);
};

export template<typename Buffer_t>
concept BufferType = eastl::is_base_of_v<BufferBase, Buffer_t> && requires {
    std::same_as<std::remove_cvref_t<decltype(Buffer_t::kMemory)>, BufferMemory>;
};


export template<typename Buffer_t>
concept BufferUploadType = BufferType<Buffer_t> && requires (Buffer_t& Buffer, ConstByteView Data) {
    {Buffer.Upload(Data, u64{})};
};

export template<typename Buffer_t>
concept BufferWriteType = BufferType<Buffer_t> && requires (Buffer_t& Buffer, ConstByteView Data) {
    {Buffer.Write(Data, u64{})};
};

export template<typename Buffer_t>
concept BufferReadType = BufferType<Buffer_t> && requires (Buffer_t& Buffer, ByteView Data) {
    {Buffer.ReadRange(Data, u64{})};
};

}
