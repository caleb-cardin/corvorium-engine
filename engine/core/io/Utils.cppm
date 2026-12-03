// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module IO:Utils;
import ResultValue;
import Logging;

namespace Corvorium::IO {

Log::Logger IOLogger{"IO"};

enum class IOError {
    Success,
    DecodeFailure
};

template<typename T>
using ResultValue = Error::ResultValueType<T, IOError>;

using ResultError = Error::ResultErrorType<IOError>;

}

