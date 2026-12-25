// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
export module Input:Types;
import CommonTypes;
import ResultValue;
import InputConsumer;
export import InputTypes;

namespace Corvorium::Input {

export enum class Error : u32 {

};

export template<class V>
using Result = ResultT<V, Error>;

export using Status = Result<void>;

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


