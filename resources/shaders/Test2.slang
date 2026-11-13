// Copyright © 2026 Caleb Cardin. All rights reserved.
#include "shaders/shared/Bindless.slangh"

#include "shaders/TestStruct.h"

struct VSOutput
{
    float4 pos   : SV_Position;
    float4 color : COLOR0;
};

[shader("vertex")]
VSOutput VertexMain(uint vid : SV_VertexID)
{
    TestStruct* ts = (TestStruct*)pc->pDraw;
    float4 color = gTextures2D[NonUniformResourceIndex(ts->texture1)]
                       .SampleLevel(
                           gSamplerStates[NonUniformResourceIndex(ts->sampler1)],
                           ts->pVertices[vid].uv,
                           0.0f
                       );
    VSOutput output;
    output.pos = float4(ts->pVertices[vid].pos.xyz, 1.0f);
    output.color = color;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VSOutput In) : SV_Target
{
    return In.color;
}
