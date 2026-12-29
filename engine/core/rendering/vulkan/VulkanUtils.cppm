// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "shaders/Bindless.hpp"

#include "EASTL/array.h"
#include "EASTL/vector.h"
#include "EASTL/span.h"

#include "vulkan/vulkan_core.h"
#include "GLFW/glfw3.h"
module Rendering:VulkanUtils;
import :Types;
import RenderingCommon;
import Logging;
import Debug;
import Flags;

import vulkan;

namespace vk::detail {
extern DispatchLoaderDynamic defaultDispatchLoaderDynamic;
}

namespace Corvorium::Rendering::Vulkan {
inline auto& VulkanDispatch = vk::detail::defaultDispatchLoaderDynamic;

Log::Logger VulkanLogger{"VulkanRendering"};

constexpr u64 kMaxTimeout = UINT64_MAX;

namespace Features {
enum class Requirement : u8 {
    Required,
    Optional
};

// Enum, Member, vulkan feature name, req/opt
// clang-format off
#define CRVM_VK_FEATURE_LIST(_macro) \
    _macro(ShaderInt64,                         vk::PhysicalDeviceFeatures2,        features.shaderInt64,                               Required, nullptr, 0) \
    _macro(ShaderInt16,                         vk::PhysicalDeviceFeatures2,        features.shaderInt16,                               Required, nullptr, 0) \
    _macro(TesselationShader,                   vk::PhysicalDeviceFeatures2,        features.tessellationShader,                        Optional, nullptr, 0) \
    _macro(GeometryShader,                      vk::PhysicalDeviceFeatures2,        features.geometryShader,                            Optional, nullptr, 0) \
    _macro(SamplerAnisotropy,                   vk::PhysicalDeviceFeatures2,        features.samplerAnisotropy,                         Optional, nullptr, 0) \
    _macro(FillModeNonSolid,                    vk::PhysicalDeviceFeatures2,        features.fillModeNonSolid,                          Required, nullptr, 0) \
    _macro(TextureArrayDynamicIndexing,         vk::PhysicalDeviceFeatures2,        features.shaderSampledImageArrayDynamicIndexing,    Required, nullptr, 0) \
    _macro(StorageImageArrayDynamicIndexing,    vk::PhysicalDeviceFeatures2,        features.shaderStorageImageArrayDynamicIndexing,    Required, nullptr, 0) \
    _macro(StorageImageReadNoFormat,            vk::PhysicalDeviceFeatures2,        features.shaderStorageImageReadWithoutFormat,       Optional, nullptr, 0) \
    _macro(StorageImageWriteNoFormat,           vk::PhysicalDeviceFeatures2,        features.shaderStorageImageWriteWithoutFormat,      Optional, nullptr, 0) \
    _macro(ShaderDrawParams,                    vk::PhysicalDeviceVulkan11Features, shaderDrawParameters,                           Required, nullptr, 0) \
    _macro(ShaderFloat16,                       vk::PhysicalDeviceVulkan12Features, shaderFloat16,                                  Required, nullptr, 0) \
    _macro(ShaderInt8,                          vk::PhysicalDeviceVulkan12Features, shaderInt8,                                     Required, nullptr, 0) \
    _macro(BufferDeviceAddress,                 vk::PhysicalDeviceVulkan12Features, bufferDeviceAddress,                            Required, nullptr, 0) \
    _macro(TimelineSemaphore,                   vk::PhysicalDeviceVulkan12Features, timelineSemaphore,                              Required, nullptr, 0) \
    _macro(DescriptorTexturePostUpdate,         vk::PhysicalDeviceVulkan12Features, descriptorBindingSampledImageUpdateAfterBind,   Required, nullptr, 0) \
    _macro(DescriptorStorageImagePostUpdate,    vk::PhysicalDeviceVulkan12Features, descriptorBindingStorageImageUpdateAfterBind,   Required, nullptr, 0) \
    _macro(DescriptorUpdateUnusedPending,       vk::PhysicalDeviceVulkan12Features, descriptorBindingUpdateUnusedWhilePending,      Required, nullptr, 0) \
    _macro(DescriptorPartiallyBound,            vk::PhysicalDeviceVulkan12Features, descriptorBindingPartiallyBound,                Required, nullptr, 0) \
    _macro(DescriptorRuntimeArray,              vk::PhysicalDeviceVulkan12Features, runtimeDescriptorArray,                         Required, nullptr, 0) \
    _macro(TextureArrayNonUniformIndexing,      vk::PhysicalDeviceVulkan12Features, shaderSampledImageArrayNonUniformIndexing,      Required, nullptr, 0) \
    _macro(StorageImageArrayNonUniformIndexing, vk::PhysicalDeviceVulkan12Features, shaderStorageImageArrayNonUniformIndexing,      Required, nullptr, 0) \
    _macro(ScalarBlockLayout,                   vk::PhysicalDeviceVulkan12Features, scalarBlockLayout,      Required, nullptr, 0) \
    _macro(DynamicRendering,                    vk::PhysicalDeviceVulkan13Features, dynamicRendering,       Required, nullptr, 0) \
    _macro(Synchronization2,                    vk::PhysicalDeviceVulkan13Features, synchronization2,       Required, nullptr, 0) \
    _macro(Maintenance5,                        vk::PhysicalDeviceVulkan14Features, maintenance5,           Optional, nullptr, VK_VERSION_1_4) \
    _macro(Maintenance6,                        vk::PhysicalDeviceVulkan14Features, maintenance6,           Optional, nullptr, VK_VERSION_1_4) \
    _macro(ShaderObject,                 vk::PhysicalDeviceShaderObjectFeaturesEXT, shaderObject,           Required, VK_EXT_SHADER_OBJECT_EXTENSION_NAME, 0) \
    _macro(TaskShader,                     vk::PhysicalDeviceMeshShaderFeaturesEXT, taskShader,             Optional, VK_EXT_MESH_SHADER_EXTENSION_NAME, 0) \
    _macro(MeshShader,                     vk::PhysicalDeviceMeshShaderFeaturesEXT, meshShader,             Optional, VK_EXT_MESH_SHADER_EXTENSION_NAME, 0) \
    _macro(RayQuery,                         vk::PhysicalDeviceRayQueryFeaturesKHR, rayQuery,               Optional, VK_KHR_RAY_QUERY_EXTENSION_NAME, 0) \
    _macro(AccelStruct,         vk::PhysicalDeviceAccelerationStructureFeaturesKHR, accelerationStructure,  Optional, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, 0) \
    _macro(RayTracingPipeline,     vk::PhysicalDeviceRayTracingPipelineFeaturesKHR, rayTracingPipeline,     Optional, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME, 0) \
    _macro(NullDescriptor,                vk::PhysicalDeviceRobustness2FeaturesKHR, nullDescriptor,         Optional, VK_KHR_ROBUSTNESS_2_EXTENSION_NAME, 0)
// clang-format on

using FeatureChain = vk::StructureChain<
    vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan11Features, vk::PhysicalDeviceVulkan12Features, vk::PhysicalDeviceVulkan13Features,
    vk::PhysicalDeviceVulkan14Features,
    vk::PhysicalDeviceShaderObjectFeaturesEXT, vk::PhysicalDeviceMeshShaderFeaturesEXT, vk::PhysicalDeviceRayQueryFeaturesKHR,
    vk::PhysicalDeviceAccelerationStructureFeaturesKHR, vk::PhysicalDeviceRayTracingPipelineFeaturesKHR,
    vk::PhysicalDeviceRobustness2FeaturesKHR
>;

enum class Features {
#define CRVM_VK_FEATURE_NAME(_id, ...) _id,
    CRVM_VK_FEATURE_LIST(CRVM_VK_FEATURE_NAME)
#undef CRVM_VK_FEATURE_NAME
    FEATURES_COUNT
};

struct FeatureDescription {
    const char* Name;
    Requirement Req;
    vk::Bool32& (*Access)(FeatureChain&);
};

inline constexpr FeatureDescription kFeatures[] = {
#define CRVM_VK_FEATURE_DESC(_id, _struct, _member, _req, ...) \
    {#_member, Requirement::_req, \
        [](FeatureChain& fc) -> vk::Bool32& {return fc.get<_struct>()._member;}},
    CRVM_VK_FEATURE_LIST(CRVM_VK_FEATURE_DESC)
#undef CRVM_VK_FEATURE_DESC
};
}

namespace Util {
vk::Bool32 DebugCallback(
    vk::DebugUtilsMessageSeverityFlagBitsEXT MessageSeverity,
    [[maybe_unused]] vk::DebugUtilsMessageTypeFlagsEXT MessageType,
    const vk::DebugUtilsMessengerCallbackDataEXT* CallbackData,
    [[maybe_unused]] void* UserData)
{
    switch (MessageSeverity)
    {
    case vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo:
        [[fallthrough]];
    case vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose:
    {
        CRVM_LOG(VulkanLogger, kInfo, "Validation: {}", CallbackData->pMessage);
        break;
    }
    case vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning:
    {
        CRVM_LOG(VulkanLogger, kWarning, "Validation: {}", CallbackData->pMessage);
        break;
    }
    case vk::DebugUtilsMessageSeverityFlagBitsEXT::eError:
    {
        CRVM_LOG(VulkanLogger, kError, "Validation: {}", CallbackData->pMessage);
        break;
    }
    default: { break; }
    }
    DebugBreak();
    return false;
}

bool GetPresentationSupport(const vk::Instance Instance, const vk::PhysicalDevice PhysicalDevice, u32 QueueFamily)
{
    return glfwGetPhysicalDevicePresentationSupport(Instance, PhysicalDevice, QueueFamily);
}

void GetSupportedRenderTargetFormats(vk::PhysicalDevice PhysicalDevice, vk::Format& ColorFormat, vk::Format& DepthFormat)
{
    auto getFormat = [PhysicalDevice](eastl::span<const vk::Format> Options, vk::FormatFeatureFlagBits FeatureFlag) -> vk::Format {
        for (const auto format: Options)
        {
            vk::FormatProperties props = PhysicalDevice.getFormatProperties(format);
            if (props.optimalTilingFeatures & FeatureFlag)
            {
                return format;
            }
        }
        return vk::Format::eUndefined;
    };

    constexpr eastl::array<vk::Format, 2> colorFormats{
        vk::Format::eR16G16B16A16Sfloat,
        vk::Format::eR8G8B8A8Unorm
    };

    constexpr eastl::array<vk::Format, 2> depthFormats{
        vk::Format::eD32SfloatS8Uint,
        vk::Format::eD24UnormS8Uint
    };

    ColorFormat = getFormat(colorFormats, vk::FormatFeatureFlagBits::eColorAttachment);
    CRVM_ASSERT_MSG(ColorFormat != vk::Format::eUndefined, "Color formats unsupported!");
    DepthFormat = getFormat(depthFormats, vk::FormatFeatureFlagBits::eDepthStencilAttachment);
    CRVM_ASSERT_MSG(DepthFormat != vk::Format::eUndefined, "Depth/Stencil formats unsupported!");
}

// ======================================================
// Helpers
// ======================================================

bool IsRectWithinExtent(const vk::Extent2D Container, const vk::Rect2D Inside)
{
    if (Inside.offset.x < 0 || Inside.offset.y < 0) return false;
    if (Inside.offset.x + Inside.extent.width > Container.width || Inside.offset.y + Inside.extent.height > Container.height) return false;
    return true;
}

bool IsRectWithinExtent(const vk::Extent3D Container, const vk::Offset3D RectOffset, const vk::Extent3D RectSize)
{
    if (RectOffset.x < 0 || RectOffset.y < 0 || RectOffset.z < 0) return false;
    if (RectOffset.x + RectSize.width > Container.width
        || RectOffset.y + RectSize.height > Container.height
        || RectOffset.z + RectSize.depth > Container.depth) return false;
    return true;
}

// ======================================================
// Conversions
// ======================================================

inline vk::Extent2D ToVulkanExtent(const Size2Du Size) { return {Size.X, Size.Y}; }
inline vk::Extent3D ToVulkanExtent(const Size3Du Size) { return {Size.X, Size.Y, Size.Z}; }
inline vk::Extent3D AugmentExtent(const vk::Extent2D Size) { return {Size.width, Size.height, 1}; }

inline vk::Offset2D ToVulkanOffset(const Offset2D Offset) { return {Offset.X, Offset.Y}; }
inline vk::Offset3D ToVulkanOffset(const Offset3D Offset) { return {Offset.X, Offset.Y, Offset.Z}; }
inline vk::Offset3D AugmentOffset(const vk::Offset2D Size) { return {Size.x, Size.y, 0}; }

inline vk::Rect2D ToVulkanRect2D(const Rect2D Rect)
{
    return {vk::Offset2D{Rect.Offset.X, Rect.Offset.Y}, vk::Extent2D{Rect.Size.X, Rect.Size.Y}};
}

inline vk::ImageUsageFlags ToVulkanType(const ImageUsageFlags Flags)
{
    vk::ImageUsageFlags outFlags{};
    if (Flags & ImageUsageFlagBits::ColorAttachment) outFlags |= vk::ImageUsageFlagBits::eColorAttachment;
    if (Flags & ImageUsageFlagBits::DepthStencilAttachment) outFlags |= vk::ImageUsageFlagBits::eDepthStencilAttachment;
    if (Flags & ImageUsageFlagBits::ShaderResource) outFlags |= vk::ImageUsageFlagBits::eSampled;
    if (Flags & ImageUsageFlagBits::Storage) outFlags |= vk::ImageUsageFlagBits::eStorage;
    if (Flags & ImageUsageFlagBits::Readback) outFlags |= vk::ImageUsageFlagBits::eTransferSrc;
    if (Flags & ImageUsageFlagBits::Upload) outFlags |= vk::ImageUsageFlagBits::eTransferDst;
    return outFlags;
}

inline vk::ShaderStageFlags ToVulkanType(const ShaderStageFlags StageFlags)
{
    vk::ShaderStageFlags outFlags{};
    if (StageFlags & ShaderStageFlagBits::Vertex) outFlags |= vk::ShaderStageFlagBits::eVertex;
    if (StageFlags & ShaderStageFlagBits::Hull) outFlags |= vk::ShaderStageFlagBits::eTessellationControl;
    if (StageFlags & ShaderStageFlagBits::Domain) outFlags |= vk::ShaderStageFlagBits::eTessellationEvaluation;
    if (StageFlags & ShaderStageFlagBits::Geometry) outFlags |= vk::ShaderStageFlagBits::eGeometry;
    if (StageFlags & ShaderStageFlagBits::Fragment) outFlags |= vk::ShaderStageFlagBits::eFragment;
    if (StageFlags & ShaderStageFlagBits::Mesh) outFlags |= vk::ShaderStageFlagBits::eMeshEXT;
    if (StageFlags & ShaderStageFlagBits::Task) outFlags |= vk::ShaderStageFlagBits::eTaskEXT;
    if (StageFlags & ShaderStageFlagBits::RtGen) outFlags |= vk::ShaderStageFlagBits::eRaygenKHR;
    if (StageFlags & ShaderStageFlagBits::RtIntersect) outFlags |= vk::ShaderStageFlagBits::eIntersectionKHR;
    if (StageFlags & ShaderStageFlagBits::RtAnyHit) outFlags |= vk::ShaderStageFlagBits::eAnyHitKHR;
    if (StageFlags & ShaderStageFlagBits::RtClosestHit) outFlags |= vk::ShaderStageFlagBits::eClosestHitKHR;
    if (StageFlags & ShaderStageFlagBits::RtMiss) outFlags |= vk::ShaderStageFlagBits::eMissKHR;
    if (StageFlags & ShaderStageFlagBits::RtCall) outFlags |= vk::ShaderStageFlagBits::eCallableKHR;
    if (StageFlags & ShaderStageFlagBits::Compute) outFlags |= vk::ShaderStageFlagBits::eCompute;
    return outFlags;
}

inline vk::ShaderStageFlagBits ToVulkanType(ShaderStageFlagBits StageFlagBit)
{
    switch (StageFlagBit)
    {
    case ShaderStageFlagBits::Vertex: return vk::ShaderStageFlagBits::eVertex;
    case ShaderStageFlagBits::Hull: return vk::ShaderStageFlagBits::eTessellationControl;
    case ShaderStageFlagBits::Domain: return vk::ShaderStageFlagBits::eTessellationEvaluation;
    case ShaderStageFlagBits::Geometry: return vk::ShaderStageFlagBits::eGeometry;
    case ShaderStageFlagBits::Fragment: return vk::ShaderStageFlagBits::eFragment;
    case ShaderStageFlagBits::Mesh: return vk::ShaderStageFlagBits::eMeshEXT;
    case ShaderStageFlagBits::Task: return vk::ShaderStageFlagBits::eTaskEXT;
    case ShaderStageFlagBits::RtGen: return vk::ShaderStageFlagBits::eRaygenKHR;
    case ShaderStageFlagBits::RtIntersect: return vk::ShaderStageFlagBits::eIntersectionKHR;
    case ShaderStageFlagBits::RtAnyHit: return vk::ShaderStageFlagBits::eAnyHitKHR;
    case ShaderStageFlagBits::RtClosestHit: return vk::ShaderStageFlagBits::eClosestHitKHR;
    case ShaderStageFlagBits::RtMiss: return vk::ShaderStageFlagBits::eMissKHR;
    case ShaderStageFlagBits::RtCall: return vk::ShaderStageFlagBits::eCallableKHR;
    case ShaderStageFlagBits::Compute: return vk::ShaderStageFlagBits::eCompute;
    default:
    {
        CRVM_ASSERT_MSG(false, "Unhandled ShaderStageFlagBit");
        return vk::ShaderStageFlagBits::eVertex;
    }
    }
}


vk::PrimitiveTopology ToVulkanType(const PrimitiveType Primitive)
{
    switch (Primitive) {
    case PrimitiveType::TriangleList:
        return vk::PrimitiveTopology::eTriangleList;
    case PrimitiveType::PointList:
        return vk::PrimitiveTopology::ePointList;
    default:
        CRVM_ASSERT_MSG(false, "Unhandled Primitive type");
        return {};
    }

}

vk::CullModeFlags ToVulkanType(const CullMode Mode)
{
    switch (Mode) {
    case CullMode::None:
        return vk::CullModeFlagBits::eNone;
    case CullMode::FrontFace:
        return vk::CullModeFlagBits::eFront;
    case CullMode::BackFace:
        return vk::CullModeFlagBits::eBack;
    default:
        CRVM_ASSERT_MSG(false, "Unhandled Cull mode");
        return {};
    }

}

vk::PolygonMode ToVulkanType(const FillMode Mode)
{
    switch (Mode) {
    case FillMode::Point:
        return vk::PolygonMode::ePoint;
    case FillMode::Line:
        return vk::PolygonMode::eLine;
    case FillMode::Face:
        return vk::PolygonMode::eFill;
    default:
        CRVM_ASSERT_MSG(false, "Unhandled Fill mode");
        return {};
    }

}

vk::Format ToVulkanType(const Format InFormat)
{
    switch (InFormat)
    {
    case Format::Undefined:
        return vk::Format::eUndefined;
    case Format::R8_Unorm:
        return vk::Format::eR8Unorm;
    case Format::RG8_Unorm:
        return vk::Format::eR8G8Unorm;
    case Format::RGBA8_Unorm:
        return vk::Format::eR8G8B8A8Unorm;
    case Format::BGRA8_Unorm:
        return vk::Format::eB8G8R8A8Unorm;
    case Format::R8_Srgb:
        return vk::Format::eR8Srgb;
    case Format::RG8_Srgb:
        return vk::Format::eR8G8Srgb;
    case Format::RGBA8_Srgb:
        return vk::Format::eR8G8B8A8Srgb;
    case Format::BGRA8_Srgb:
        return vk::Format::eB8G8R8A8Srgb;
    case Format::R16_Sfloat:
        return vk::Format::eR16Sfloat;
    case Format::RG16_Sfloat:
        return vk::Format::eR16G16Sfloat;
    case Format::RGBA16_Sfloat:
        return vk::Format::eR16G16B16A16Sfloat;
    case Format::R32_Sfloat:
        return vk::Format::eR32Sfloat;
    case Format::RG32_Sfloat:
        return vk::Format::eR32G32Sfloat;
    case Format::RGB32_Sfloat:
        return vk::Format::eR32G32B32Sfloat;
    case Format::RGBA32_Sfloat:
        return vk::Format::eR32G32B32A32Sfloat;
    case Format::R32_Uint:
        return vk::Format::eR32Uint;
    case Format::RG32_Uint:
        return vk::Format::eR32G32Uint;
    case Format::RGB32_Uint:
        return vk::Format::eR32G32B32Uint;
    case Format::RGBA32_Uint:
        return vk::Format::eR32G32B32A32Uint;
    case Format::D32_Sfloat_S8_Uint:
        return vk::Format::eD32SfloatS8Uint;
    case Format::D32_Sfloat:
        return vk::Format::eD32Sfloat;
    case Format::D24_Unorm_S8_Uint:
        return vk::Format::eD24UnormS8Uint;
    default:
        CRVM_ASSERT_MSG(false, "Unsupported Format");
        return vk::Format::eUndefined;
    }
}

Format FromVulkanType(const vk::Format InFormat)
{
    switch (InFormat)
    {
    case vk::Format::eUndefined:
        return Format::Undefined;
    case vk::Format::eR8Unorm:
        return Format::R8_Unorm;
    case vk::Format::eR8G8Unorm:
        return Format::RG8_Unorm;
    case vk::Format::eR8G8B8A8Unorm:
        return Format::RGBA8_Unorm;
    case vk::Format::eB8G8R8A8Unorm:
        return Format::BGRA8_Unorm;
    case vk::Format::eR8Srgb:
        return Format::R8_Srgb;
    case vk::Format::eR8G8Srgb:
        return Format::RG8_Srgb;
    case vk::Format::eR8G8B8A8Srgb:
        return Format::RGBA8_Srgb;
    case vk::Format::eB8G8R8A8Srgb:
        return Format::BGRA8_Srgb;
    case vk::Format::eR16Sfloat:
        return Format::R16_Sfloat;
    case vk::Format::eR16G16Sfloat:
        return Format::RG16_Sfloat;
    case vk::Format::eR16G16B16A16Sfloat:
        return Format::RGBA16_Sfloat;
    case vk::Format::eR32Sfloat:
        return Format::R32_Sfloat;
    case vk::Format::eR32G32Sfloat:
        return Format::RG32_Sfloat;
    case vk::Format::eR32G32B32Sfloat:
        return Format::RGB32_Sfloat;
    case vk::Format::eR32G32B32A32Sfloat:
        return Format::RGBA32_Sfloat;
    case vk::Format::eR32Uint:
        return Format::R32_Uint;
    case vk::Format::eR32G32Uint:
        return Format::RG32_Uint;
    case vk::Format::eR32G32B32Uint:
        return Format::RGB32_Uint;
    case vk::Format::eR32G32B32A32Uint:
        return Format::RGBA32_Uint;
    case vk::Format::eD32SfloatS8Uint:
        return Format::D32_Sfloat_S8_Uint;
    case vk::Format::eD32Sfloat:
        return Format::D32_Sfloat;
    case vk::Format::eD24UnormS8Uint:
        return Format::D24_Unorm_S8_Uint;
    default:
        CRVM_ASSERT_MSG(false, "Unsupported Format");
        return Format::Undefined;
    }
}

constexpr u8 FormatTexelSize(const Format InFormat)
{
    static constexpr u8 _8b = 1;
    static constexpr u8 _16b = 2;
    static constexpr u8 _32b = 4;
    switch (InFormat)
    {
    case Format::R8_Unorm:
        [[fallthrough]];
    case Format::R8_Srgb:
        return _8b;

    case Format::RG8_Unorm:
        [[fallthrough]];
    case Format::RG8_Srgb:
        return _8b * 2;

    case Format::RGBA8_Unorm:
        [[fallthrough]];
    case Format::RGBA8_Srgb:
        [[fallthrough]];
    case Format::BGRA8_Unorm:
        [[fallthrough]];
    case Format::BGRA8_Srgb:
        return _8b * 4;

    case Format::R16_Sfloat:
        return _16b;

    case Format::RG16_Sfloat:
        return _16b * 2;

    case Format::RGBA16_Sfloat:
        return _16b * 4;

    case Format::R32_Sfloat:
        [[fallthrough]];
    case Format::R32_Uint:
        return _32b;

    case Format::RG32_Sfloat:
        [[fallthrough]];
    case Format::RG32_Uint:
        return _32b * 2;

    case Format::RGB32_Sfloat:
        [[fallthrough]];
    case Format::RGB32_Uint:
        return _32b * 3;

    case Format::RGBA32_Sfloat:
        [[fallthrough]];
    case Format::RGBA32_Uint:
        return _32b * 4;

    case Format::D32_Sfloat_S8_Uint:
        return _32b + _8b;
    case Format::D32_Sfloat:
        return _32b;
    case Format::D24_Unorm_S8_Uint:
        return _32b;

    case Format::Undefined:
        [[fallthrough]];
    default:
        CRVM_ASSERT_MSG(false, "Unexpected format.");
        return 0;
    }
}

const char* ToString(const Shader::BindlessResourceType Type)
{
    switch (Type)
    {
    case Shader::BindlessResourceType::Texture2D:
        return "Texture2D";
    case Shader::BindlessResourceType::StorageTexture2D:
        return "StorageTexture2D";
    case Shader::BindlessResourceType::Texture3D:
        return "Texture3D";
    case Shader::BindlessResourceType::TextureCube:
        return "TextureCube";
    case Shader::BindlessResourceType::Sampler:
        return "Sampler";
    case Shader::BindlessResourceType::SamplerComp:
        return "SamplerComp";
    default:
        CRVM_ASSERT_MSG(false, "Unexpected shader resource type.");
        return "";
    }
}

vk::IndexType ToVulkanType(const IndexBufferType InType)
{
    switch (InType)
    {
    case IndexBufferType::U8:
        return vk::IndexType::eUint8;
    case IndexBufferType::U16:
        return vk::IndexType::eUint16;
    case IndexBufferType::U32:
        return vk::IndexType::eUint32;
    default:
        CRVM_ASSERT_MSG(false, "Unexpected index buffer type.");
        return {};
    }
}
}
}
