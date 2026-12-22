// Copyright © 2026 Caleb Cardin. All rights reserved.
import Common;
import Color;

struct VertexOut {
    float4 Position : SV_Position;
    float2 UV;
    float4 Color;
};

[shader("vertex")]
VertexOut VertexMain(uint vid : SV_VertexID)
{
    ReadPtr<UIShaderDrawParams> drawParams = GetDrawParams<UIShaderDrawParams>();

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
    ReadPtr<UIShaderDrawParams> drawParams = GetDrawParams<UIShaderDrawParams>();
    float4 color = vertex.Color * SampleTexture2D(drawParams->Tex, vertex.UV);
    return color;
}
