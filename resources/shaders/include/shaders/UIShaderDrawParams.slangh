// Copyright © 2026 Caleb Cardin. All rights reserved.
#pragma once

#include "shaders/SharedDef.hpp"

SHADER_NAMESPACE_OPEN

SHADER_PUBLIC struct UIVertex {
    SHADER_PUBLIC float2 Position;
    SHADER_PUBLIC float2 UV;
    SHADER_PUBLIC uint Color;
};

SHADER_PUBLIC struct UIShaderDrawParams {
    SHADER_PUBLIC float2 uScale;
    SHADER_PUBLIC float2 uTranslate;
    SHADER_PUBLIC GPUPtr<UIVertex> VertexBuffer;
    SHADER_PUBLIC TextureAccessor Tex;
};

SHADER_NAMESPACE_CLOSE

