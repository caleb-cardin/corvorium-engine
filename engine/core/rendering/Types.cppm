// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/string.h"
#include "EASTL/vector.h"
export module Rendering:Types;
import RenderingCommon;
import ResultValue;
import CommonTypes;
export import RenderingCommon;
import RenderEvents;
import Primitives;

namespace Corvorium {
namespace Rendering {

export enum class RenderingAPI : u8 {
    Auto,
    Vulkan,
    DX12
};

struct RenderCreateParams {
    eastl::vector<eastl::string> ShaderIncludePaths;
    RenderCreatedEvent& CreatedEvent;
};

export enum class RenderResult {
    Success = 0,
    InitializationFailed,
    AlreadyInitialized,
    InvalidParameters,
    InvalidHandle,
    NotSupported,
    NotReady,

    // Framebuffer/swapchain
    WindowMinimized,
    SwapchainOOD,

    ResourceNotFound,

    ShaderCompilationFailure,
    InternalError
};

export template<class V>
using ResultValue = Error::ResultValueType<V, RenderResult>;

using ResultError = Error::ResultErrorType<RenderResult>;

export namespace Internal {
struct Shader {};

struct Buffer {};

struct Image {};

struct Mesh {};

struct Pipeline {};
}

export using ShaderHandle = HandleType<Internal::Shader>;
export using BufferHandle = HandleType<Internal::Buffer>;
export using ImageHandle = HandleType<Internal::Image>;
export using MeshHandle = HandleType<Internal::Mesh>;
export using PipelineHandle = HandleType<Internal::Pipeline>;

export enum class RenderBeginOp : u8 {
    Clear,
    Load
};

export enum class PrimitiveType : u8 {
    Default,
    PointList,
    TriangleList = Default
};

export enum class DepthTestType : u8 {
    Default,
    Disabled = Default,
    Opaque,
    Transparent
};

export enum class ColorBlendType : u8 {
    None,
    Alpha,
    Additive
};

export struct CRVM_API GraphicsPipelineCreateParams {
    ShaderHandle Module;
    PrimitiveType Primitive;
    DepthTestType DepthTest;
    ColorBlendType ColorBlend;
};

export enum class SamplerPreset : u8 {
    LinearClamp,
    LinearWrap,
    NearestClamp,
    NearestWrap,
    Anisotropic,
    ShadowCompare
};

export enum class BufferUsage : u8 {
    ShaderResource,
    Index,
    Indirect
};

export enum class BufferType : u8 {
    GPU,
    HostVisible,
    Dynamic,
    Readback
};

export enum class BufferUploadMode : u8 {
    Immediate,
    Batched,
    Async
};

export using DeviceAddress = u64;

export enum class IndexBufferType : u8 {
    u8,
    u16,
    u32
};

export struct CRVM_API BufferCreateParams {
    BufferUsage Usage{};
    BufferType Access{};
    u64 SizeBytes{0};
    const char* DebugName{};
};

export struct CRVM_API ArrayCreateParams {
    BufferUsage Usage{};
    u64 Count{0};
    const char* DebugName{};
};

export struct CRVM_API BufferRange {
    BufferHandle Handle{};
    u64 Offset{};
    u64 Size{};
};

export struct CRVM_API ImageUpload {
    ImageHandle Image{};
    Rect2D Region{};
    ByteView Data{};
    Format DataFormat{};
    u32 ImageRowLength{};
    bool DiscardContents{true};
};

}
}
