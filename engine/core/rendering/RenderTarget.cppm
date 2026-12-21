// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/array.h"
#include "EASTL/type_traits.h"
export module Rendering:RenderTarget;
import :Types;
namespace Corvorium::Rendering {

class IRenderCore;

export class CRVM_API RenderTarget {
public:
    RenderTarget() = default;
    ~RenderTarget();

    Size2Du GetSize() const {return Size;}
    void Resize(Size2Du NewSize);

    ImageHandle GetColorImage() const;
    ImageHandle GetDepthImage() const;

private:
    friend class Renderer;

    struct FrameImages {
        ImageHandle Color{};
        ImageHandle Depth{};
    };

    IRenderCore* Core{};
    Size2Du Size{};
    eastl::array<FrameImages, kMaxFramesInFlight> Images;

    void CreateOrRecreate();
};

}

