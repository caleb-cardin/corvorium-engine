// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/optional.h"
#include "EASTL/vector.h"

#include "glm/vec4.hpp"
export module Asset:Material;
import :Types;
import TypeDefs;
import Primitives;
namespace Corvorium {
namespace Asset {

export enum class TextureWrap : u8 {
    Clamp,
    Repeat,
    Mirror
};

export enum class TextureFilter : u8 {
    Nearest,
    Linear,
    NearestMipNearest,
    NearestMipLinear,
    LinearMipNearest,
    LinearMipLinear
};

export struct CRVM_API SamplerDesc {
    TextureWrap WrapU{};
    TextureWrap WrapV{};
    TextureFilter MinFilter{};
    TextureFilter MagFilter{};
};

export template<typename TextureRef>
struct CRVM_API TextureSlot {
    TextureRef Texture{};
    u32 UVSet{};
};

export struct CRVM_API Texture {
    Size2Du Size{};
    eastl::vector<RGBA8> Buffer{};
    SamplerDesc Sampler{};
};

export template<typename TextureRef>
struct CRVM_API MaterialDesc {
    glm::vec4 BaseColorFactor{1.f};
    f32 MetallicFactor{1.f};
    f32 RoughnessFactor{1.f};

    eastl::optional<TextureSlot<TextureRef>> BaseColorTexture{};
    eastl::optional<TextureSlot<TextureRef>> MetallicRoughnessTexture{};
};

}
}
