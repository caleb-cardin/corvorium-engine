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
import Logging;

namespace Corvorium::Rendering {
export extern CRVM_API Log::Logger RenderLogger; // This needs to be exposed due to the exported templates

export enum class RenderingAPI : u8 {
    Auto,
    Vulkan,
    DX12
};

struct RenderCreateParams {
    eastl::vector<eastl::string> ShaderIncludePaths;
    RenderCreatedEvent& CreatedEvent;
};

export enum class Error : u32 {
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

constexpr const char* ToString(const Error Err)
{
    switch (Err)
    {
    case Error::InitializationFailed: return "InitializationFailed";
    case Error::AlreadyInitialized: return "AlreadyInitialized";
    case Error::InvalidParameters: return "InvalidParameters";
    case Error::InvalidHandle: return "InvalidHandle";
    case Error::NotSupported: return "NotSupported";
    case Error::NotReady: return "NotReady";
    case Error::WindowMinimized: return "WindowMinimized";
    case Error::SwapchainOOD: return "SwapchainOOD";
    case Error::ResourceNotFound: return "ResourceNotFound";
    case Error::ShaderCompilationFailure: return "ShaderCompilationFailure";
    case Error::ShaderInterfaceMismatch: return "ShaderInterfaceMismatch";
    case Error::InternalError: return "InternalError";
    default: return "Unknown";
    }
}


export template<class V>
using Result = ResultT<V, Error>;

export using Status = Result<void>;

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
    Indirect,
    Staging,
};

export enum class BufferMemory : u8 {
    GPU,
    Mapped,
    Readback
};

export using DeviceAddress = u64;

export enum class IndexBufferType : u8 {
    U8,
    U16,
    U32
};

export struct CRVM_API BufferCreateParams {
    BufferUsage Usage{};
    BufferMemory Memory{};
    u64 SizeBytes{0};
    const char* DebugName{};
};

export struct CRVM_API BufferDesc {
    BufferUsage Usage{};
    u64 SizeBytes{0};
    const char* DebugName{};
};

export struct CRVM_API ArrayDesc {
    BufferUsage Usage{};
    u64 Count{0};
    const char* DebugName{};
};

export struct CRVM_API BufferUploadDesc {
    BufferHandle Buffer{};
    ConstByteView Data{};
    u64 Offset{};
};

export struct CRVM_API BufferCopyDesc {
    BufferHandle Src{};
    u64 SrcOffset{};
    BufferHandle Dst{};
    u64 DstOffset{};
    u64 Size{};
};

export struct CRVM_API ImageUploadDesc {
    ImageHandle Image{};
    Rect3D Region{};
    ConstByteView Data{};
    Format DataFormat{};
    u32 ImageRowLength{};
    bool DiscardContents{false};
};

}

