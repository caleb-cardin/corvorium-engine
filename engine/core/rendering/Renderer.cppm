// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/Assert.hpp"

#include "EASTL/fixed_vector.h"
#include "EASTL/unique_ptr.h"

export module Rendering:Renderer;
import :Types;
import :RenderCore;
export import :GPUArray;
export import :Buffer;
import Event;

namespace Corvorium::Rendering {
export class CRVM_API Renderer {
public:
    Renderer(RenderingAPI Api, Event::GlobalEventBus* InEventHandler, const RenderCreateParams& Params);
    ~Renderer();

    bool BeginFrame(OS::WindowHandle Window) { return RenderCore->BeginFrame(Window) == RenderResult::Success; }
    bool EndFrame(OS::WindowHandle Window) { return RenderCore->EndFrame(Window) == RenderResult::Success; }

    template<BufferType Type>
    Buffer<Type> NewBuffer(const BufferCreateParams& Params);

    template<typename T, BufferType Type>
    GPUArray<T, Type> NewArray(const BufferCreateParams& Params);

private:
    Auto<Event::GlobalEventBus*> EventHandler{nullptr};
    eastl::fixed_vector<Event::EventRegisterTag, 2, false> UnsubEventList{};
    eastl::unique_ptr<IRenderCore> RenderCore{nullptr};
};
}
