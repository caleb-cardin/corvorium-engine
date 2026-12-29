// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/span.h"
export module TypeDefs;
import std;

export namespace Corvorium {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

using f32 = float;
using f64 = double;

using b8 = u8;
using b16 = u16;
using b32 = u32;
using b64 = u64;

using c8 = char;
using c16 = char16_t;
using c32 = char32_t;

namespace Detail {
template<typename T>
concept Boolean = std::is_convertible_v<T, bool>;

using SourceLocation = std::source_location;
}

using Byte = std::byte;

// TODO : move these to Byte
using ByteView = eastl::span<u8>;
using ConstByteView = eastl::span<const u8>;

}
