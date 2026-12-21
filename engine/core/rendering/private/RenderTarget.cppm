// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "EASTL/utility.h"
module Rendering:RenderTargetImpl;
import :RenderTarget;
import :RenderCore;

namespace Corvorium::Rendering {
RenderTarget::~RenderTarget() {}
void RenderTarget::Resize(const Size2Du NewSize)
{
    Size = NewSize;
    CreateOrRecreate();
}

ImageHandle RenderTarget::GetColorImage() const
{
    return Images[Core->GetCurrentFrame()].Color;
}
ImageHandle RenderTarget::GetDepthImage() const
{
    return Images[Core->GetCurrentFrame()].Depth;
}

void RenderTarget::CreateOrRecreate()
{
    CRVM_ASSERT(Core);
    for (auto& [color, depth] : Images)
    {
        if (color)
        {
            Core->ImageDestroy(color);
            color = {};
        }
        if (depth)
        {
            Core->ImageDestroy(depth);
            depth = {};
        }
        Format colorFormat, depthFormat;
        Core->GetRenderTargetFormats(&colorFormat, &depthFormat);

        if (Size.X == 0 || Size.Y == 0) continue;

        auto imgRes = Core->ImageCreate(Size, colorFormat, ImageUsageFlagBits::ColorAttachment | ImageUsageFlagBits::ShaderResource);
        CRVM_ASSERT(imgRes.has_value());
        color = eastl::move(imgRes.value());

        imgRes = Core->ImageCreate(Size, depthFormat, ImageUsageFlagBits::DepthStencilAttachment);
        CRVM_ASSERT(imgRes.has_value());
        depth = eastl::move(imgRes.value());
    }
}
}
