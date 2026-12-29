// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Logging.hpp"
export module Rendering:TransientFrameArray;
import :Array;
import :Types;

namespace Corvorium::Rendering {
export template<typename T>
class CRVM_API TransientFrameArray {
public:
    TransientFrameArray() = default;
    ~TransientFrameArray() = default;

    TransientFrameArray(const TransientFrameArray&) = default;
    TransientFrameArray& operator=(const TransientFrameArray&) = default;

    TransientFrameArray(TransientFrameArray&&) noexcept = default;
    TransientFrameArray& operator=(TransientFrameArray&&) noexcept = default;

    void Write(eastl::span<const T> Data, const u64 Offset = 0)
    {
        CRVM_LOG_RETURN_IF(Offset + Data.size() > SectionSize,
                           /*void*/
                           ;,
                           RenderLogger,
                           kWarning,
                           "TransientFrameArray attempting to write out of bounds");
        const u32 currentFrame = Array.GetCore()->GetCurrentFrame();
        const u64 index = SectionSize * currentFrame + Offset;
        Array.Write(Data, index);
    }

    void Resize(const u64 NewSize)
    {
        if (NewSize < SectionSize) return;
        Array.Resize(NewSize * kMaxFramesInFlight);
        SectionSize = NewSize;
    }

    [[nodiscard]] u64 GetSize() const { return SectionSize; }
    [[nodiscard]] u64 GetFrameOffset() const { return Array.GetCore()->GetCurrentFrame() * SectionSize  * sizeof(T); }
    [[nodiscard]] BufferHandle GetHandle() const { return Array.GetHandle(); }

    Shader::GPUPtr<T> Ptr(const u64 Index = 0)
    {
        const u32 currentFrame = Array.GetCore()->GetCurrentFrame();
        return Array.Ptr(currentFrame * SectionSize + Index);
    }

private:
    friend class Renderer;
    MappedArray<T> Array{};
    u64 SectionSize{};
};
}
