// Copyright © 2026 Caleb Cardin. All rights reserved.
#include "shaders/Bindless.h"
#include "shaders/UIShaderDrawParams.slangh"

struct VertexOut {
    float4 Position : SV_Position;
    float2 UV;
    float4 Color;
};

float3 SrgbToLinear(float3 Srgb)
{
    bool3 cutoff = Srgb <= 0.04045;
    float3 lower = Srgb / 12.92;
    float3 upper = pow((Srgb + 0.055) / 1.055, 2.4);
    return select(cutoff, lower, upper);
}

[shader("vertex")]
VertexOut VertexMain(uint vid : SV_VertexID)
{
    UIShaderDrawParams* drawParams = (UIShaderDrawParams*)pc->pDraw;

    UIVertex vertex = drawParams.VertexBuffer[vid];

    VertexOut vertOut;
    vertOut.Color = unpackUnorm4x8ToFloat(vertex.Color);
    vertOut.Color.rgb = SrgbToLinear(vertOut.Color.rgb);
    vertOut.UV = vertex.UV;
    vertOut.Position = float4(vertex.Position * drawParams->uScale + drawParams->uTranslate, 0.0, 1.0);
    return vertOut;
}


[shader("fragment")]
float4 FragmentMain(VertexOut vertex) : SV_Target
{
    UIShaderDrawParams* drawParams = (UIShaderDrawParams*)pc->pDraw;
    float4 color = vertex.Color * gTextures2D[NonUniformResourceIndex(drawParams->Tex.Texture)]
                           .SampleLevel(
                               gSamplerStates[NonUniformResourceIndex(drawParams->Tex.Sampler)],
                               vertex.UV,
                               0.0f
                           );
    return color;
}
