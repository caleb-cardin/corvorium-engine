// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef BINDLESS_H
#define BINDLESS_H

#include "SharedDef.h"

#ifdef __SLANG__

#define BINDLESS_STRUCT_PC(_structType, _name)  \
struct PC {_structType* _name;}                 \
SLANG_PUSH_CONSTANT ConstantBuffer<PC> gPC;     \

SLANG_BINDING(0, 0) Texture2D<float4> BINDLESS_TEXTURE_ARRAY[];
SLANG_BINDING(0, 1) SamplerState BINDLESS_SAMPLER_ARRAY[];
// GLOBAL_BINDING(0, 2) SamplerComparisonState gCompSamplers[];
// GLOBAL_BINDING(0, 3) RWTexture2D<float3> gStorageTextures[];
#endif

#endif
