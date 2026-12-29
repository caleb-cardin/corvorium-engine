// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/fixed_vector.h"
#include "EASTL/string.h"
#include "EASTL/unique_ptr.h"

export module Rendering:Renderer;
import :Types;
import :RenderCore;
export import :Buffer;
export import :Array;
export import :TransientFrameArray;
export import :RenderTarget;
import Event;

namespace Corvorium::Rendering {
export class CRVM_API Renderer {
public:
    Renderer();
    ~Renderer();

    void Initialize(RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const eastl::vector<eastl::string>& ShaderIncludePaths);

    [[nodiscard]] IRenderCore* GetCore() const {return RenderCore.get();}

    template<BufferType Buffer_t>
    Buffer_t CreateBuffer(const BufferDesc& Desc)
    {
        CRVM_ASSERT(RenderCore);
        auto result = RenderCore->BufferCreate(BufferCreateParams{
            Desc.Usage,
            Buffer_t::kMemory,
            Desc.SizeBytes,
            Desc.DebugName
        });
        CRVM_ASSERT(result);
        Buffer_t buffer{};
        buffer.Core = RenderCore.get();
        buffer.Handle = result.value();
        buffer.Usage = Desc.Usage;
        buffer.SizeBytes = Desc.SizeBytes;
        return buffer;
    }

    template<ArrayType Array_t>
    Array_t CreateArray(const ArrayDesc& Desc)
    {
        CRVM_ASSERT(RenderCore);
        Array_t array{};
        array.Buffer = CreateBuffer<typename Array_t::BufferT>(BufferDesc{
            .Usage = Desc.Usage,
            .SizeBytes = sizeof(typename Array_t::ElementT) * Desc.Count,
            .DebugName = Desc.DebugName
        });
        array.Count = Desc.Count;
        return array;
    }

    template<typename T>
    TransientFrameArray<T> CreateTransientFrameArray(const ArrayDesc& Desc)
    {
        CRVM_ASSERT(RenderCore);
        TransientFrameArray<T> frameArray{};
        frameArray.Array = CreateArray<MappedArray<T>>(ArrayDesc{
            Desc.Usage,
            Desc.Count * kMaxFramesInFlight,
            Desc.DebugName
        });
        frameArray.SectionSize = Desc.Count;
        return frameArray;
    }

    [[nodiscard]] RenderTarget CreateRenderTarget(Size2Du Size = {0, 0}) const;

private:
    Auto<Event::GlobalEventBus*> EventHandler{nullptr};
    eastl::unique_ptr<IRenderCore> RenderCore{nullptr};
};


}
