// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "common/FlagTypeMacro.hpp"

#include "EASTL/optional.h"
#include "EASTL/vector.h"

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
export module Asset:Geometry;
import :Types;
import Flags;

namespace Corvorium {
namespace Asset {

export enum class VertexAttributeFlagBits {
    None = 0,
    Position FLAG_BIT(0),
    Uv0 FLAG_BIT(1),
    Uv1 FLAG_BIT(2),
    Normal FLAG_BIT(3),
    Tangent FLAG_BIT(4),
    Color FLAG_BIT(5),
};

DECLARE_FLAG_TYPE_EXPORT(VertexAttributeFlags, VertexAttributeFlagBits, Asset)

export struct CRVM_API Vertex {
    glm::vec3 Position{0.f};
    glm::vec2 Uv0{0.f};
    glm::vec2 Uv1{0.f};
    SNormVec4 Normal{0.f};
    SNormVec4 Tangent{0.f};
    RGBA8 Color{1};
};

export template<typename MaterialRef>
struct CRVM_API Primitive {
    u32 IndicesOffset{};
    u32 IndicesSize{};
    VertexAttributeFlags Attributes{};
    eastl::optional<MaterialRef> Material{};
};

export template<typename MaterialRef>
struct CRVM_API Mesh {
    eastl::vector<Primitive<MaterialRef>> Primitives{};
    eastl::vector<Vertex> Vertices{};
    eastl::vector<u32> Indices{};
};

}
}
