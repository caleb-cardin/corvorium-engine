// Copyright © 2026 Caleb Cardin. All rights reserved.
#include "shaders/shared/Bindless.h"

#include "shaders/TestStruct.h"

struct PC {TestStruct* pts;}
SLANG_PUSH_CONSTANT ConstantBuffer<PC> gPC;

[shader("vertex")]
float4 VertexMain(uint vid : SV_VertexID)
{
    TestStruct* ts = gPC->pts;
    float4 color = BINDLESS_TEXTURE_ARRAY[NonUniformResourceIndex(ts->texture1)]
                   .Sample(BINDLESS_SAMPLER_ARRAY[NonUniformResourceIndex(ts->sampler1)], ts->pVertices[vid].uv);
    return color;
}

[shader("fragment")]
float4 FragmentMain(float4 InColor)
{
    return InColor;
}
