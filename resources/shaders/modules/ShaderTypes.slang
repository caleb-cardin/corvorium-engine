// Copyright © 2026 Caleb Cardin. All rights reserved.
module ShaderTypes;
#include "shaders/SharedDef.hpp"
#include "shaders/TestStruct.h"
#include "shaders/UIShaderDrawParams.h"
#include "shaders/TestCubeDrawParams.h"

public typealias ReadPtr<T> = Ptr<T, Access.Read>;
