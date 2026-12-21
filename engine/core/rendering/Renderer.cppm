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
export import :Array;
export import :Buffer;
export import :RenderTarget;
import Event;

namespace Corvorium::Rendering {
export class CRVM_API Renderer {
public:
    Renderer();
    ~Renderer();

    void Initialize(RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const eastl::vector<eastl::string>& ShaderIncludePaths);

    [[nodiscard]] IRenderCore* GetCore() const {return RenderCore.get();}

    template<BufferType Type>
    Buffer<Type> CreateBuffer(const BufferCreateParams& Params);

    template<typename T, BufferType Type>
    Array<T, Type> CreateArray(const ArrayCreateParams& Params);

    RenderTarget CreateRenderTarget(Size2Du Size = {0, 0}) const;

private:
    Auto<Event::GlobalEventBus*> EventHandler{nullptr};
    eastl::unique_ptr<IRenderCore> RenderCore{nullptr};
};

template<BufferType Type>
Buffer<Type> Renderer::CreateBuffer(const BufferCreateParams& Params)
{
    CRVM_ASSERT(RenderCore);
    CRVM_ASSERT(Params.Access == Type); // TODO: theres a better way to handle this
    auto result = RenderCore->BufferCreate(Params);
    CRVM_ASSERT(result.has_value());
    Buffer<Type> buffer{};
    buffer.Core = RenderCore.get();
    buffer.Handle = result.value();
    buffer.Usage = Params.Usage;
    buffer.SizeBytes = Params.SizeBytes;
    return buffer;
}

template<typename T, BufferType Type>
Array<T, Type> Renderer::CreateArray(const ArrayCreateParams& Params)
{
    CRVM_ASSERT(RenderCore);
    Array<T, Type> array{};
    array.InnerBuffer = CreateBuffer<Type>(BufferCreateParams{
        .Usage = Params.Usage,
        .Access = Type,
        .SizeBytes = sizeof(T) * Params.Count,
        .DebugName = Params.DebugName
    });
    array.Count = Params.Count;
    return array;
}

}
