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
    ShaderInterfaceMismatch,

    InternalError
};

export template<class V>
using ResultValue = Error::ResultValueType<V, RenderResult>;

using ResultError = Error::ResultErrorType<RenderResult>;

export namespace Internal {
struct ShaderStage {};
struct ShaderProgram {};

struct Buffer {};

struct Image {};

struct Mesh {};

}

export using ShaderStageHandle = HandleType<Internal::ShaderStage>;
export using ShaderProgramHandle = HandleType<Internal::ShaderProgram>;
export using BufferHandle = HandleType<Internal::Buffer>;
export using ImageHandle = HandleType<Internal::Image>;
export using MeshHandle = HandleType<Internal::Mesh>;

export enum class RenderBeginOp : u8 {
    Clear,
    Load
};

export enum class PrimitiveType : u8 {
    TriangleList,
    PointList,
    Default = TriangleList
};

export enum class DepthTestType : u8 {
    Disabled,
    Opaque,
    Transparent,
    Default = Disabled
};

export enum class ColorBlendType : u8 {
    None,
    Alpha,
    Additive,
    Default = None
};

export enum class CullMode : u8 {
    None,
    FrontFace,
    BackFace,
    Default = None
};

export enum class FillMode : u8 {
    Point,
    Line,
    Face,
    Default = Face
};

export struct CRVM_API RenderState {
    PrimitiveType Primitive{PrimitiveType::Default};
    DepthTestType DepthTest{DepthTestType::Default};
    ColorBlendType ColorBlend{ColorBlendType::Default};
    CullMode Cull{CullMode::Default};
    FillMode Fill{FillMode::Default};
    bool operator==(const RenderState&) const = default;
};

export struct CRVM_API ShaderProgramDesc {
    ShaderStageHandle Vertex{};
    ShaderStageHandle TessHull{};
    ShaderStageHandle TessDomain{};
    ShaderStageHandle Geometry{};
    ShaderStageHandle Task{};
    ShaderStageHandle Mesh{};
    ShaderStageHandle Fragment{};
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
