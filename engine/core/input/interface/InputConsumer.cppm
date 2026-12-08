// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
export module InputConsumer;
export import InputTypes;
namespace Corvorium::Input {
export class CRVM_API IInputConsumer {
public:
    virtual ~IInputConsumer() = default;

    virtual void Submit(InputRecord&& Record) = 0;
};
}

