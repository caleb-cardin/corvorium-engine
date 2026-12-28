// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module ImportUtils;
export import ResultValue;
export import Logging;

namespace Corvorium::Import {
export Log::Logger ImportLogger{"Import"};

export enum class Error {
    InvalidAssetFile,
    ImageDecodeFailure,
    InternalError
};

export template<typename T>
using Result = ResultT<T, Error>;

export using Status = Result<void>;
}
