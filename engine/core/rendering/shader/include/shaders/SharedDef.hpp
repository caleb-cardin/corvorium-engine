// Copyright © 2026 Caleb Cardin. All rights reserved.
#pragma once

#ifdef __cplusplus

#include "glm/glm.hpp"
#include "EASTL/type_traits.h"

#define SHADER_PUBLIC
#define SHADER_NAMESPACE_OPEN namespace Corvorium::Shader {
#define SHADER_NAMESPACE_CLOSE } // namespace Corvorium::Shader

SHADER_NAMESPACE_OPEN
using float2 = glm::vec2;
using float3 = glm::vec3;
using float4 = glm::vec4;
using float4x4 = glm::mat4;
using uint = uint32_t;
using u64 = uint64_t;

template<typename T> requires eastl::is_trivially_copyable_v<T> || eastl::is_same_v<T, void>
struct GPUPtr {
    GPUPtr() = default;

    explicit GPUPtr(const u64 DeviceAddress)
        : Address{DeviceAddress} {}

    constexpr operator bool() const { return Address != 0; }

    [[nodiscard]] GPUPtr<void> VoidCast() const {return GPUPtr<void>(Address);}

    template<typename U>
    [[nodiscard]] GPUPtr<U> TypeCast() const {return GPUPtr<U>(Address);}
private:
    u64 Address{0};
};

template<typename T> requires eastl::is_trivially_copyable_v<T> || eastl::is_same_v<T, void>
struct GPUSpan {
    GPUSpan() = default;

    explicit GPUSpan(GPUPtr<T> Ptr, const u64 Count)
        : Ptr{Ptr}
        , Count{Count} {}

private:
    GPUPtr<T> Ptr{0};
    u64 Count{0};
};

SHADER_NAMESPACE_CLOSE

#else // Slang
#define SHADER_PUBLIC public
#define SHADER_NAMESPACE_OPEN
#define SHADER_NAMESPACE_CLOSE

SHADER_PUBLIC typealias GPUPtr<T> = Ptr<T>;

SHADER_PUBLIC struct GPUSpan<T> {
    GPUPtr<T> Ptr;
    uint64_t Count;
};

#endif

SHADER_NAMESPACE_OPEN
SHADER_PUBLIC struct TextureAccessor {
    SHADER_PUBLIC uint Texture;
    SHADER_PUBLIC uint Sampler;
};

SHADER_PUBLIC struct FrameData {
    SHADER_PUBLIC float4x4 ViewPerspective;
};

SHADER_PUBLIC struct PushData {
    SHADER_PUBLIC GPUPtr<FrameData> pFrame;
    SHADER_PUBLIC GPUPtr<void> pDraw;
};
SHADER_NAMESPACE_CLOSE

