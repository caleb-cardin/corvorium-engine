// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/span.h"
export module InputRecordListener;
export import InputTypes;
namespace Corvorium::Input {

export class CRVM_API IInputRecordListener {
public:
    virtual ~IInputRecordListener() = default;

    virtual void Deliver(eastl::span<const InputRecord> Events) = 0;
    virtual DeviceFlags Commit() = 0;
    virtual void Block(DeviceFlags BlockedDeviceClaims) = 0;
};

}

