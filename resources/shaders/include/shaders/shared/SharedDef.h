// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef SHARED_STRUCT_H
#define SHARED_STRUCT_H

#define BINDLESS_PARAMETER_STRUCT BindlessIndices
#define BINDLESS_TEXTURE_ARRAY gTextures
#define BINDLESS_SAMPLER_ARRAY gSamplers

#define BINDLESS_PARAMETER_STRUCT_NAME "BindlessIndices"
#define BINDLESS_TEXTURE_ARRAY_NAME "gTextures"
#define BINDLESS_SAMPLER_ARRAY_NAME "gSamplers"

#ifdef __cplusplus

#include "glm/glm.hpp"

#define SLANG_STRUCT struct alignas(16)

#define SHADER_NAMESPACE_OPEN namespace Corvorium::Shader {
#define SHADER_NAMESPACE_CLOSE } // namespace Corvorium::Shader

namespace Corvorium::Shader {

using float2 = glm::vec2;
using float3 = glm::vec3;
using float4 = glm::vec4;
using float4x4 = glm::mat4;
using uint = uint32_t;

}

#define SLANG_BINDING(_set, _binding)
#define SLANG_PUSH_CONSTANT

#define SLANG_GLOBAL_BINDING(_set, _binding)

#else // Slang

#define SHADER_NAMESPACE_OPEN
#define SHADER_NAMESPACE_CLOSE

#define SLANG_BINDING(_set, _binding) [[vk::binding(_binding, _set)]]
#define SLANG_PUSH_CONSTANT [[vk::push_constant]]

#define SLANG_STRUCT struct

#endif

#endif
