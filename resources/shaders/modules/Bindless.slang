// Copyright © 2026 Caleb Cardin. All rights reserved.
module Bindless;
import Math;
__exported import ShaderTypes;

[[vk::binding(0, 0)]] internal Texture2D<float4> gTextures2D[];
[[vk::binding(1, 0)]] internal RWTexture2D<float4> gStorageTextures[];
[[vk::binding(2, 0)]] internal Texture3D<float4> gTextures3D[];
[[vk::binding(3, 0)]] internal TextureCube<float4> gTextureCubes[];
[[vk::binding(4, 0)]] internal SamplerState gSamplerStates[];
[[vk::binding(5, 0)]] internal SamplerComparisonState gSamplerComparisonStates[];

public float4 SampleTexture2D(TextureAccessor Accessor, Vector2 UV)
{
    return gTextures2D[NonUniformResourceIndex(Accessor.Texture)]
                           .SampleLevel(
                               gSamplerStates[NonUniformResourceIndex(Accessor.Sampler)],
                               UV,
                               0.0f
                           );
}
