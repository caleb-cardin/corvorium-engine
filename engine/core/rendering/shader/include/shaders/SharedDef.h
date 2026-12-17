// Copyright © 2026 Caleb Cardin. All rights reserved.
#ifndef SHARED_STRUCT_H
#define SHARED_STRUCT_H

#ifdef __cplusplus

#include "glm/glm.hpp"
#include "EASTL/type_traits.h"

#define SHADER_NAMESPACE_OPEN namespace Corvorium::Shader {
#define SHADER_NAMESPACE_CLOSE } // namespace Corvorium::Shader

SHADER_NAMESPACE_OPEN
using float2 = glm::vec2;
using float3 = glm::vec3;
using float4 = glm::vec4;
using float4x4 = glm::mat4;
using uint = uint32_t;
using u64 = uint64_t;

using TextureIndex = uint;
using SamplerIndex = uint;
using StorageIndex = uint;

template<typename T> requires eastl::is_trivially_copyable_v<T> || eastl::is_same_v<T, void>
struct GPUPtr {
    GPUPtr() = default;

    explicit GPUPtr(const u64 DeviceAddress)
        : Address{DeviceAddress} {}

    constexpr operator bool() const { return Address != 0; }

    GPUPtr<void> VoidCast() const {return GPUPtr<void>(Address);}
    template<typename U>
    GPUPtr<U> TypeCast() const {return GPUPtr<U>(Address);}
private:
    u64 Address{0};
};

template<typename T> requires eastl::is_trivially_copyable_v<T> || eastl::is_same_v<T, void>
struct GPUSpan {
    GPUSpan() = default;

    explicit GPUSpan(GPUPtr<T> Ptr, u64 Count)
        : Ptr{Ptr}
        , Count{Count} {}

private:
    GPUPtr<T> Ptr;
    u64 Count;
};

struct TextureAccessor {
    uint Texture;
    uint Sampler;
};

struct FrameData {};

struct PushData {
    GPUPtr<FrameData> pFrame;
    GPUPtr<void> pDraw;
};

SHADER_NAMESPACE_CLOSE

#else // Slang

#define SHADER_NAMESPACE_OPEN
#define SHADER_NAMESPACE_CLOSE

#define SLANG_GLOBAL_BINDING(_set, _binding) [[vk::binding(_binding, _set)]]

struct TextureAccessor {
    uint Texture;
    uint Sampler;
};

public typealias GPUPtr<T> = Ptr<T>;

struct GPUSpan<T> {
    GPUPtr<T> Ptr;
    uint64_t Count;
};

struct FrameData {};
struct PushData {
    GPUPtr<FrameData> pFrame;
    GPUPtr<void> pDraw;
};
[[vk::push_constant]]
ConstantBuffer<PushData> pc;

#endif

#endif
