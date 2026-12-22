// Copyright © 2026 Caleb Cardin. All rights reserved.
module ShaderTypes;
#include "shaders/SharedDef.hpp"
#include "shaders/TestStruct.slangh"
#include "shaders/UIShaderDrawParams.slangh"
#include "shaders/ColoredMeshDrawParams.slangh"

public typealias ReadPtr<T> = Ptr<T, Access.Read>;
