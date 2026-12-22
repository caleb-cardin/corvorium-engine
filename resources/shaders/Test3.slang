// Copyright © 2026 Caleb Cardin. All rights reserved.
import Common;
struct VertexOutput {
    float4 pos   : SV_Position;
    float2 uv;
};

[shader("vertex")]
VertexOutput VertexMain(uint VertexId : SV_VertexID)
{
    ReadPtr<TestCubeDrawParams> drawParams = GetDrawParams<TestCubeDrawParams>();
    Matrix4 m = Translation(drawParams->Translation);
    Matrix4 mvp = mul(GetFrameData()->ModelView, m);

    VertexOutput output;
    output.pos = mul(mvp, Vector4(drawParams->VertexBuffer[VertexId].Position.xyz, 1.0));
    output.uv = drawParams->VertexBuffer[VertexId].UV;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput vout) : SV_Target
{
    ReadPtr<TestCubeDrawParams> drawParams = GetDrawParams<TestCubeDrawParams>();
    float4 color = SampleTexture2D(drawParams->ColorTexture, vout.uv);
    return color;
}
