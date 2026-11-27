// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/FlagTypeMacro.hpp"

#include "EASTL/optional.h"
#include "EASTL/string.h"
export module RenderingCommon;
import CommonTypes;
export import Flags;

export import :Primitives;

namespace Corvorium {
namespace Rendering {
export struct CRVM_API Size2D {
    u32 X;
    u32 Y;
};

export struct CRVM_API Size3D {
    u32 X;
    u32 Y;
    u32 Z;
};

export enum class ImageUsageFlagBits : u8 {
    None = 0,
    ColorAttachment FLAG_BIT(0),
    DepthStencilAttachment FLAG_BIT(1),
    ShaderResource FLAG_BIT(2),
    Storage FLAG_BIT(3),
    Upload FLAG_BIT(4),
    Readback FLAG_BIT(5),

    TransferMask = Upload | Readback
};

DECLARE_FLAG_TYPE_EXPORT(ImageUsageFlags, ImageUsageFlagBits, Rendering);

export enum class ShaderStageFlagBits : u16 {
    None = 0,

    Vertex FLAG_BIT(0),
    Hull FLAG_BIT(1),
    Domain FLAG_BIT(2),
    Geometry FLAG_BIT(3),
    Fragment FLAG_BIT(4),

    Mesh FLAG_BIT(5),
    Task FLAG_BIT(6),

    RtGen FLAG_BIT(7),
    RtIntersect FLAG_BIT(8),
    RtAnyHit FLAG_BIT(9),
    RtClosestHit FLAG_BIT(10),
    RtMiss FLAG_BIT(11),
    RtCall FLAG_BIT(12),

    Compute FLAG_BIT(13),
};

DECLARE_FLAG_TYPE_EXPORT(ShaderStageFlags, ShaderStageFlagBits, Rendering)

export enum class Format {
    Undefined,
    R8_Unorm, RG8_Unorm, RGBA8_Unorm, BGRA8_Unorm,
    R8_Srgb, RG8_Srgb, RGBA8_Srgb, BGRA8_Srgb,
    R16_Sfloat, RG16_Sfloat, RGBA16_Sfloat,
    R32_Sfloat, RG32_Sfloat, RGB32_Sfloat, RGBA32_Sfloat,
    R32_Uint, RG32_Uint, RGB32_Uint, RGBA32_Uint,
    D32_Sfloat, D24_Unorm_S8Uint,
};

}
}
