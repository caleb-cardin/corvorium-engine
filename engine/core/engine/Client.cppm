// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
export module CorvoriumEngine:Client;
import TypeDefs;

namespace Corvorium {
export class Engine;

export class CRVM_API Client {
public:
    virtual ~Client() = default;

    virtual i32 Run() = 0;

    virtual void Update(f32 DeltaTime) = 0;
    virtual void Render() = 0;
};
}
