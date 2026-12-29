// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module MemoryUtils;
import TypeDefs;

import std;
namespace Corvorium {

export constexpr u64 Kb(const u64 Count) {return Count * 1024;}
export constexpr u64 Mb(const u64 Count) {return Kb(Count) * 1024;}
export constexpr u64 Gb(const u64 Count) {return Mb(Count) * 1024;}

export constexpr u64 AlignPow2(const u64 In, u64& Align)
{
    if (!std::has_single_bit(Align)) Align = std::bit_ceil(Align);
    return In + (Align - 1) & ~(Align - 1);
}

export constexpr u64 Align(const u64 In, const u64 Align)
{
    const u64 remainder = In % Align;
    return remainder == 0 ? In : In + (Align - remainder);
}

}

