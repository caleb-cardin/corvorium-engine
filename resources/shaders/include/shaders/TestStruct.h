// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef TEST_STRUCT_H
#define TEST_STRUCT_H

#include "shaders/shared/SharedDef.h"

SHADER_NAMESPACE_OPEN

SLANG_STRUCT Vertex {
    float4 pos;
    float2 uv;
};

SLANG_STRUCT TestStruct {
    Vertex* pVertices;
    uint texture1;
    uint sampler1;
};

SHADER_NAMESPACE_CLOSE

#endif
