// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
export module Input:Types;
import CommonTypes;
import ResultValue;
import InputConsumer;
export import InputTypes;

namespace Corvorium {
namespace Input {

export enum class InputResult : u32 {

};

export template<class V>
using ResultValue = Error::ResultValueType<V, InputResult>;

export using ResultError = Error::ResultErrorType<InputResult>;

export enum class DeviceKind : u8 {
    Key,
    Mouse,
    Gamepad
};

export struct CRVM_API ControlId {
    DeviceKind Kind;
    u8 DeviceIndex;
    u16 Code;
};
}
}

