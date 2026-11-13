// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "shaders/shared/Bindless.slangh"
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "shaders/shared/Bindless.slangh"

#include "slang/slang.h"
#include "slang/slang-com-ptr.h"

#include "EASTL/array.h"
#include "EASTL/optional.h"
#include "EASTL/set.h"
#include "EASTL/sort.h"
#include "EASTL/string_hash_map.h"
module ShaderCompiler:CompileContextImpl;
import :CompileContext;
import :ConversionHelpers;
import :ShaderProgram;
import Flags;

namespace Corvorium::ShaderCompiler {
// TODO bindless refactor

ResultValue<ShaderProgram> CompileContext::Compile(const eastl::string& File) const
{
    CRVM_ASSERT(Session.get());
    Slang::ComPtr<slang::IBlob> diagnostics;
    Slang::ComPtr<slang::IModule> module{Session->loadModule(File.c_str(), diagnostics.writeRef())};
    CRVM_LOG_RETURN_IF(!module,
                       ResultError(ShaderCompilerError::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to load shader module: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    i32 entryPointCount = module->getDefinedEntryPointCount();
    eastl::vector<Slang::ComPtr<slang::IEntryPoint>> entryPoints{};
    entryPoints.reserve(entryPointCount);
    for (i32 i = 0; i < entryPointCount; ++i)
    {
        Slang::ComPtr<slang::IEntryPoint> entry{nullptr};
        SlangResult res = module->getDefinedEntryPoint(i, entry.writeRef());
        CRVM_LOG_CONTINUE_IF(SLANG_FAILED(res), ShaderCompilerLogger, kError, "Failed to get defined shader entry point.");
        entryPoints.emplace_back(eastl::move(entry));
    }

    eastl::vector<slang::IComponentType*> components;
    components.emplace_back(module.get());
    for (const auto& entry: entryPoints)
    {
        components.emplace_back(static_cast<slang::IComponentType*>(entry.get()));
    }

    Slang::ComPtr<slang::IComponentType> composite{nullptr};
    SlangResult res = Session->createCompositeComponentType(
        components.data(),
        static_cast<SlangInt>(components.size()),
        composite.writeRef(),
        diagnostics.writeRef());
    CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                       ResultError(ShaderCompilerError::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to compose shader: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    Slang::ComPtr<slang::IComponentType> linkedProg{nullptr};
    res = composite->link(linkedProg.writeRef(), diagnostics.writeRef());
    CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                       ResultError(ShaderCompilerError::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to link shader program: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    Slang::ComPtr<slang::IBlob> byteCodeBlob{nullptr};
    res = linkedProg->getTargetCode(0, byteCodeBlob.writeRef(), diagnostics.writeRef());
    CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                       ResultError(ShaderCompilerError::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to get shader byte code: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    ShaderProgram shader;
    shader.ByteCode.resize(byteCodeBlob->getBufferSize());
    std::memcpy(shader.ByteCode.data(), byteCodeBlob->getBufferPointer(), byteCodeBlob->getBufferSize());

    ResultValue<BindlessShaderReflection> result = BindlessReflect(linkedProg, File);
    CRVM_LOG_RETURN_IF(!result.has_value(), ResultError(result.error()), ShaderCompilerLogger, kError, "Shader reflection failed.");
    shader.ReflectionLayout = eastl::move(result.value());

    return shader;
}

ResultValue<BindlessShaderReflection> CompileContext::BindlessReflect(Slang::ComPtr<slang::IComponentType>& LinkedProgram,
                                                                      const eastl::string& File) const
{
    Slang::ComPtr<slang::IBlob> diagnostics{};
    slang::ProgramLayout* programLayout = LinkedProgram->getLayout(0, diagnostics.writeRef());
    CRVM_LOG_RETURN_IF(!programLayout,
                       ResultError(ShaderCompilerError::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to get shader layout: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    BindlessShaderReflection reflect{};

    reflect.Type = GetShaderPipeline(programLayout);

    u32 parameterCount = programLayout->getParameterCount();
    for (u32 i = 0; i < parameterCount; ++i)
    {
        slang::VariableLayoutReflection* varLayout = programLayout->getParameterByIndex(i);
        slang::TypeLayoutReflection* typeLayout = varLayout->getTypeLayout();
        eastl::string name = varLayout->getName();


        slang::ParameterCategory paramCategory = typeLayout->getParameterCategory();
        slang::TypeLayoutReflection* elemTypeLayout = typeLayout->getElementTypeLayout();
        switch (paramCategory)
        {
        case slang::ParameterCategory::DescriptorTableSlot:
        {
            u32 set = static_cast<u32>(varLayout->getOffset(slang::ParameterCategory::DescriptorTableSlot));
            u32 binding = static_cast<u32>(varLayout->getBindingSpace(slang::ParameterCategory::DescriptorTableSlot));
            CRVM_LOG_CONTINUE_IF(typeLayout->getKind() != slang::TypeReflection::Kind::Array,
                                 ShaderCompilerLogger,
                                 kError,
                                 "Unexpected bindless global is not an array: {}",
                                 name);


            CRVM_LOG_CONTINUE_IF(typeLayout->getElementCount() != SLANG_UNBOUNDED_SIZE,
                                 ShaderCompilerLogger,
                                 kError,
                                 "Unexpected bindless global array is not unbounded: {}",
                                 name);


            Shader::BindlessResourceAccess access{};
            Shader::BindlessResourceType type{};
            switch (elemTypeLayout->getKind())
            {
            case slang::TypeReflection::Kind::Resource:
            {
                if (const SlangResourceAccess slangAccess = elemTypeLayout->getResourceAccess(); slangAccess == SLANG_RESOURCE_ACCESS_READ)
                {
                    access = Shader::BindlessResourceAccess::Read;
                }
                else if (slangAccess == SLANG_RESOURCE_ACCESS_READ_WRITE)
                {
                    access = Shader::BindlessResourceAccess::ReadWrite;
                }
                else
                {
                    CRVM_LOG(ShaderCompilerLogger, kError, "Unexpected bindless global array has unexpected access: {}", name);
                    continue;
                }

                u32 checkShape = elemTypeLayout->getResourceShape() & SLANG_RESOURCE_BASE_SHAPE_MASK;
                if (checkShape == SLANG_TEXTURE_2D) type = Shader::BindlessResourceType::Texture2D;
                else if (checkShape == SLANG_TEXTURE_3D) type = Shader::BindlessResourceType::Texture3D;
                else if (checkShape == SLANG_TEXTURE_CUBE) type = Shader::BindlessResourceType::TextureCube;
                break;
            }
            case slang::TypeReflection::Kind::SamplerState:
            {
                access = Shader::BindlessResourceAccess::None;
                type = Shader::BindlessResourceType::Sampler;
                break;
            }
            default:
            {
                CRVM_LOG(ShaderCompilerLogger, kError, "Unexpected bindless global array has unexpected element type: {}", name);
                return ResultError(ShaderCompilerError::ShaderReflectionFailure);
            }
            }

            const Shader::BindlessDesc* it = eastl::find_if(
                Shader::kBindlessArray.begin(),
                Shader::kBindlessArray.end(),
                [&](const Shader::BindlessDesc& Desc) {
                    return Desc.Name == name;
                });
            CRVM_LOG_RETURN_IF(it == Shader::kBindlessArray.end(), ResultError(ShaderCompilerError::ShaderReflectionFailure), ShaderCompilerLogger, kError, "Unexpected bindless global array: {}", name);

            if (it->Set != set || it->Binding != binding || it->Type != type || it->Access != access)
            {
                CRVM_LOG(ShaderCompilerLogger, kError, "Expected bindless global array properties did not match: {}", name);
                return ResultError(ShaderCompilerError::ShaderReflectionFailure);
            }
        }
        case slang::ParameterCategory::PushConstantBuffer:
        {
            auto offset = static_cast<u32>(varLayout->getOffset());
            CRVM_LOG_IF(offset != 0, ShaderCompilerLogger, kError, "Unexpected push constant '{}' with offset={}", name, offset);
            auto size = static_cast<u32>(elemTypeLayout->getSize(slang::ParameterCategory::PushConstantBuffer));
            CRVM_LOG_IF(size != sizeof(Shader::PushData), ShaderCompilerLogger, kError, "Unexpected push constant '{}' with size={}", name, offset);

            break;
        }
        default: break;
        }
    }

    u32 entryPointCount = static_cast<u32>(programLayout->getEntryPointCount());
    for (u32 i = 0; i < entryPointCount; ++i)
    {
        BindlessShaderReflection::EntryPoint& newEntryPoint = reflect.EntryPoints.emplace_back();
        slang::EntryPointReflection* entryPoint = programLayout->getEntryPointByIndex(i);
        newEntryPoint.Name = entryPoint->getName();
        newEntryPoint.Stage = FromSlangType(entryPoint->getStage());
    }

    return reflect;
}

ShaderPipelineType CompileContext::GetShaderPipeline(slang::ProgramLayout* ProgramLayout)
{
    static constexpr ShaderStageFlags RasterExclusiveFlags{
        ShaderStageFlagBits::Vertex |
        ShaderStageFlagBits::Domain |
        ShaderStageFlagBits::Hull |
        ShaderStageFlagBits::Geometry
    };
    static constexpr ShaderStageFlags MeshExclusiveFlags{
        ShaderStageFlagBits::Mesh |
        ShaderStageFlagBits::Task
    };
    static constexpr ShaderStageFlags RaytracingExclusiveFlags{
        ShaderStageFlagBits::RtGen |
        ShaderStageFlagBits::RtIntersect |
        ShaderStageFlagBits::RtAnyHit |
        ShaderStageFlagBits::RtClosestHit |
        ShaderStageFlagBits::RtMiss |
        ShaderStageFlagBits::RtCall
    };
    static constexpr ShaderStageFlags ComputeExclusiveFlags{
        ShaderStageFlagBits::Compute
    };

    // Note: ordering of the elements of the following arrays needs to remain respective to each other.

    static constexpr eastl::array<const ShaderStageFlags*, 4> ExclusiveFlags{
        &RasterExclusiveFlags,
        &MeshExclusiveFlags,
        &RaytracingExclusiveFlags,
        &ComputeExclusiveFlags,
    };
    static constexpr eastl::array<ShaderPipelineType, 4> Types{
        ShaderPipelineType::Rasterization,
        ShaderPipelineType::Mesh,
        ShaderPipelineType::Rasterization,
        ShaderPipelineType::Compute
    };

    ShaderPipelineType predictedType{ShaderPipelineType::Unknown};
    ShaderStageFlags stages{ShaderStageFlagBits::None};

    SlangUInt entryPointCount = ProgramLayout->getEntryPointCount();
    eastl::multiset<ShaderStageFlagBits> stageBitSet{};
    for (SlangUInt i = 0; i < entryPointCount; ++i)
    {
        slang::EntryPointReflection* entryPoint = ProgramLayout->getEntryPointByIndex(i);
        ShaderStageFlagBits thisStage = FromSlangType(entryPoint->getStage());
        stageBitSet.insert(thisStage);
        stages |= thisStage;
    }

    for (u8 i = 0; const auto* exclusiveFlags: ExclusiveFlags)
    {
        if (predictedType == ShaderPipelineType::Unknown)
        {
            if (stages & *exclusiveFlags)
            {
                predictedType = Types[i];
            }
        }
        else if (stages & *exclusiveFlags)
        {
            return ShaderPipelineType::Unknown;
        }
        ++i;
    }

    if (predictedType == ShaderPipelineType::Unknown)
    {
        // The only way this will be reached is if the shader file ONLY contains a fragment shader,
        // as this is the only flag not exclusively grouped. Still an invalid file.
        return ShaderPipelineType::Unknown;
    }
    else if (predictedType == ShaderPipelineType::Rasterization)
    {
        // Checking required counts
        if (stageBitSet.count(ShaderStageFlagBits::Vertex) != 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Fragment) != 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Geometry) > 1) //optional
        {
            return ShaderPipelineType::Unknown;
        }
        // If either domain or hull, count of both must be one
        if (stages & ShaderStageFlagBits::Domain || stages & ShaderStageFlagBits::Hull)
        {
            if (stageBitSet.count(ShaderStageFlagBits::Domain) != 1 || //required
                stageBitSet.count(ShaderStageFlagBits::Hull) != 1) //required
            {
                return ShaderPipelineType::Unknown;
            }
        }
    }
    else if (predictedType == ShaderPipelineType::Mesh)
    {
        if (stageBitSet.count(ShaderStageFlagBits::Mesh) != 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Fragment) != 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Task) > 1) //optional
        {
            return ShaderPipelineType::Unknown;
        }
    }
    else if (predictedType == ShaderPipelineType::Raytracing)
    {
        // Note: This assumes the count of other RT shaders is correct, since simple count checking isn't a robust way to check for this.
        if (stageBitSet.count(ShaderStageFlagBits::RtGen) < 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Fragment) != 0) //invalid
        {
            return ShaderPipelineType::Unknown;
        }
    }
    else if (predictedType == ShaderPipelineType::Compute)
    {
        if (stageBitSet.count(ShaderStageFlagBits::Compute) != 1 || //required
            stageBitSet.count(ShaderStageFlagBits::Fragment) != 0) //invalid
        {
            return ShaderPipelineType::Unknown;
        }
    }

    return predictedType;
}
}
