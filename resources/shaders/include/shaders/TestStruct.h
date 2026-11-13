// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef TEST_STRUCT_H
#define TEST_STRUCT_H

#include "shaders/shared/SharedDef.slangh"

SHADER_NAMESPACE_OPEN

struct Vertex {
    float4 pos;
    float2 uv;
};

struct TestStruct {
    Vertex* pVertices;
    uint count;
    uint texture1;
    uint sampler1;
};

SHADER_NAMESPACE_CLOSE

#endif
