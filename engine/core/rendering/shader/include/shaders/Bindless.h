// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef BINDLESS_H
#define BINDLESS_H

#include "SharedDef.h"

#ifdef __cplusplus
#include "EASTL/array.h"
#include "EASTL/string.h"

SHADER_NAMESPACE_OPEN

enum class BindlessResourceType : uint8_t {
    Texture2D,
    StorageTexture2D,
    Texture3D,
    TextureCube,
    Sampler,
    SamplerComp
};

struct BindlessDesc {
const char* Name;
uint32_t Set;
uint32_t Binding;
BindlessResourceType Type;
uint32_t Weight;
};

inline static constexpr eastl::array<BindlessDesc, 6> kBindlessArray {
    BindlessDesc{"gTextures2D", 0, 0,  BindlessResourceType::Texture2D, 6},
    BindlessDesc{"gStorageTextures", 0, 1, BindlessResourceType::StorageTexture2D, 1},
    BindlessDesc{"gTextures3D", 0, 2, BindlessResourceType::Texture3D, 2},
    BindlessDesc{"gTextureCubes", 0, 3, BindlessResourceType::TextureCube, 2},
    BindlessDesc{"gSamplerStates", 0, 4, BindlessResourceType::Sampler, 2},
    BindlessDesc{"gSamplerComparisonStates", 0, 5, BindlessResourceType::SamplerComp, 1},
};
inline static constexpr uint32_t kBindlessArraySize = static_cast<uint32_t>(eastl::size(kBindlessArray));
SHADER_NAMESPACE_CLOSE

#endif

#ifdef __SLANG__
SLANG_GLOBAL_BINDING(0, 0) Texture2D<float4> gTextures2D[];
SLANG_GLOBAL_BINDING(0, 1) RWTexture2D<float4> gStorageTextures[];
SLANG_GLOBAL_BINDING(0, 2) Texture3D<float4> gTextures3D[];
SLANG_GLOBAL_BINDING(0, 3) TextureCube<float4> gTextureCubes[];
SLANG_GLOBAL_BINDING(0, 4) SamplerState gSamplerStates[];
SLANG_GLOBAL_BINDING(0, 5) SamplerComparisonState gSamplerComparisonStates[];
#endif

#endif
