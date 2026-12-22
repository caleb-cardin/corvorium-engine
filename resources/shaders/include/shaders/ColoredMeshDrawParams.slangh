// Copyright © 2026 Caleb Cardin. All rights reserved.
#pragma once

#include "shaders/SharedDef.hpp"

SHADER_NAMESPACE_OPEN

SHADER_PUBLIC struct ModelVertex {
    SHADER_PUBLIC float3 Position;
    SHADER_PUBLIC float2 UV;
};

SHADER_PUBLIC struct TestCubeDrawParams {
    SHADER_PUBLIC GPUPtr<ModelVertex> VertexBuffer;
    SHADER_PUBLIC TextureAccessor ColorTexture;
    SHADER_PUBLIC float3 Translation;
};

SHADER_NAMESPACE_CLOSE

