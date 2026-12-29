// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/type_traits.h"
export module Primitives;
import TypeDefs;
namespace Corvorium {

export template<typename T> requires eastl::is_arithmetic_v<T>
struct Size2D {
    using Type = T;
    T X{0};
    T Y{0};

    constexpr bool operator==(const Size2D<T>& Other)
    {
        return X == Other.X && Y == Other.Y;
    }
};

export using Size2Du = Size2D<u32>;
export using Size2Di = Size2D<i32>;
export using Size2Df = Size2D<f32>;
export using Size2Dd = Size2D<f64>;

export using Offset2D = Size2D<i32>;

export struct CRVM_API Rect2D {
    Offset2D Offset{};
    Size2Du Size{};
};

export template<typename T> requires eastl::is_arithmetic_v<T>
struct Size3D {
    using Type = T;
    T X{0};
    T Y{0};
    T Z{0};

    constexpr bool operator==(const Size3D<T>& Other)
    {
        return X == Other.X && Y == Other.Y && Z == Other.Z;
    }
};

export using Size3Du = Size3D<u32>;
export using Size3Di = Size3D<i32>;
export using Size3Df = Size3D<f32>;
export using Size3Dd = Size3D<f64>;

export using Offset3D = Size3D<i32>;

export struct CRVM_API Rect3D {
    Rect3D() = default;
    Rect3D(const Rect2D& Lower)
        : Offset{Lower.Offset.X, Lower.Offset.Y, 0}
        , Size{Lower.Size.X, Lower.Size.Y, 1}
    {}
    Offset3D Offset{};
    Size3Du Size{};
};

}

