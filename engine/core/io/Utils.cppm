// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module IO:Utils;
import ResultValue;
import Logging;

namespace Corvorium::IO {

Log::Logger IOLogger{"IO"};

enum class Error : u32 {
    DecodeFailure
};

template<typename T>
using Result = ResultT<T, Error>;

using Status = Result<void>;

}

