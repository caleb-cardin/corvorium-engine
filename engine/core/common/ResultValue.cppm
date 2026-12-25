// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module ResultValue;
import std;

export namespace Corvorium {
template<typename V, typename E>
using ResultT = std::expected<V, E>;
template<typename E>
using Fail = std::unexpected<E>;
}
