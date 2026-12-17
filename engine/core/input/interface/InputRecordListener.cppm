// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/span.h"
export module InputRecordListener;
export import InputTypes;
namespace Corvorium::Input {

export using InputRecordProcessFn = void(*)(f32 DeltaTime);

export class CRVM_API IInputRecordListener {
public:
    virtual ~IInputRecordListener() = default;

    virtual void Deliver(eastl::span<const InputRecord> Records) = 0;
    virtual DeviceFlags GetClaimedDevices() = 0;
};

}

