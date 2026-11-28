// Copyright © 2026 Caleb Cardin. All rights reserved.
#include "shaders/shared/Bindless.slangh"

#include "shaders/TestStruct.h"

static const float2 kPositions[6] = float2[6](
    float2(-0.66, -0.66),
    float2(-0.66, 0.66),
    float2(0.66, 0.66),
    float2(-0.66, -0.66),
    float2(0.66, 0.66),
    float2(0.66, -0.66),
);

static const float2 kUVs[6] = float2[6](
    float2(0.0, 0.0),
    float2(0.0, 1.0),
    float2(1.0, 1.0),
    float2(0.0, 0.0),
    float2(1.0, 1.0),
    float2(1.0, 0.0),
);

struct VSOutput
{
    float4 pos   : SV_Position;
    float2 uv;
};

[shader("vertex")]
VSOutput VertexMain(uint vid : SV_VertexID)
{
    static_assert(sizeof(TestStruct) == 8, "Size of draw data parameters != 8.");

    VSOutput output;
    output.pos = float4(kPositions[vid], 0.5f, 1.0f);
    output.uv = kUVs[vid];
    return output;
}

[shader("fragment")]
float4 FragmentMain(VSOutput In) : SV_Target
{
    TestStruct* ts = (TestStruct*)pc->pDraw;
    float4 color = gTextures2D[NonUniformResourceIndex(ts->TestImage.Texture)]
                           .SampleLevel(
                               gSamplerStates[NonUniformResourceIndex(ts->TestImage.Sampler)],
                               In.uv,
                               0.0f
                           );
    return color;
}
