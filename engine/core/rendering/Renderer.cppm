// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/unique_ptr.h"

export module Rendering:Renderer;
import :Types;
import :RenderCore;
export import :GPUArray;
export import :Buffer;

namespace Corvorium::Rendering {

export class CRVM_API Renderer {
    inline static class eastl::unique_ptr<Renderer> gRenderer {};
public:
    Renderer();
    ~Renderer();

    static bool Initialize(RenderingAPI Api, const RenderCreateParams& Params);
    static Renderer* Get() { return gRenderer.get();}

    bool BeginFrame(OS::WindowHandle Window) {return RenderCore->BeginFrame(Window) == RenderResult::Success;}
    void EndFrame(OS::WindowHandle Window) {RenderCore->EndFrame(Window) == RenderResult::Success;}

    template<BufferType Type>
    Buffer<Type> NewBuffer(const BufferCreateParams& Params);

    template<typename T, BufferType Type>
    GPUArray<T, Type> NewArray(const BufferCreateParams& Params);

private:
    eastl::unique_ptr<IRenderCore> RenderCore{nullptr};
};

}

