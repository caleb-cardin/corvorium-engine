// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "glm/gtc/packing.hpp"
export module Asset:Types;
import TypeDefs;
namespace Corvorium::Asset {

export struct CRVM_API SNormVec4 {
    explicit SNormVec4(const f32 Scalar)
    : Value{glm::packSnorm3x10_1x2(glm::vec4{Scalar})}
    {}
    explicit SNormVec4(const glm::vec4 Vector)
        : Value{glm::packSnorm3x10_1x2(Vector)}
    {}
    [[nodiscard]] glm::vec4 Unpack() const {return glm::unpackSnorm3x10_1x2(Value);}

    SNormVec4& operator=(const glm::vec4 Vector)
    {
        Value = glm::packSnorm3x10_1x2(Vector);
        return *this;
    }

    u32 Value{glm::packSnorm3x10_1x2(glm::vec4{0.f})};
};

export struct CRVM_API RGBA8 {
    RGBA8() = default;

    explicit RGBA8(const u8 Value)
        : R{Value}, G{Value}, B{Value}, A{Value}
    {}
    RGBA8(const u8 Red, const u8 Green, const u8 Blue, const u8 Alpha)
        : R{Red}, G{Green}, B{Blue}, A{Alpha}
    {}
    RGBA8(const f32 Red, const f32 Green, const f32 Blue, const f32 Alpha)
        : R{glm::packUnorm1x8(Red)}
        , G{glm::packUnorm1x8(Green)}
        , B{glm::packUnorm1x8(Blue)}
        , A{glm::packUnorm1x8(Alpha)}
    {}
    explicit RGBA8(const glm::vec4 Vector)
        : R{glm::packUnorm1x8(Vector.r)}
        , G{glm::packUnorm1x8(Vector.g)}
        , B{glm::packUnorm1x8(Vector.b)}
        , A{glm::packUnorm1x8(Vector.a)}
    {}

    u8 R{0};
    u8 G{0};
    u8 B{0};
    u8 A{0};
};

}

