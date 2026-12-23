// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include <slang/slang.h>

#include "common/Assert.hpp"
#include "common/Logging.hpp"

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

import :Utils;
import Flags;

namespace Corvorium::ShaderCompiler {
ResultValue<CompiledShader> CompileContext::CompileShader(const eastl::string& ShaderFile) const
{
    CRVM_ASSERT(Session.get());
    Slang::ComPtr<slang::IBlob> diagnostics;
    const Slang::ComPtr<slang::IModule> module{Session->loadModule(ShaderFile.c_str(), diagnostics.writeRef())};
    CRVM_LOG_RETURN_IF(!module,
                       ResultError(ShaderCompilerResult::ShaderCompileFailure),
                       ShaderCompilerLogger,
                       kError,
                       "Failed to load shader module: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    CompiledShader compiledShader{};
    i32 entryPointCount = module->getDefinedEntryPointCount();
    eastl::vector<Slang::ComPtr<slang::IEntryPoint>> entryPoints{};
    entryPoints.reserve(entryPointCount);
    compiledShader.EntryPoints.reserve(entryPointCount);
    for (i32 i = 0; i < entryPointCount; ++i)
    {
        Slang::ComPtr<slang::IEntryPoint> entry{nullptr};
        SlangResult res = module->getDefinedEntryPoint(i, entry.writeRef());
        CRVM_LOG_CONTINUE_IF(SLANG_FAILED(res), ShaderCompilerLogger, kError, "Failed to get defined shader entry point.");

        auto* entryComponent = static_cast<slang::IComponentType*>(entry.get());
        Slang::ComPtr<slang::IComponentType> composite{nullptr};
        res = Session->createCompositeComponentType(
            &entryComponent,
            1,
            composite.writeRef(),
            diagnostics.writeRef());
        CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                           ResultError(ShaderCompilerResult::ShaderCompileFailure),
                           ShaderCompilerLogger,
                           kError,
                           "Failed to compose shader: {}",
                           reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

        Slang::ComPtr<slang::IComponentType> linkedProg{nullptr};
        res = composite->link(linkedProg.writeRef(), diagnostics.writeRef());
        CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                           ResultError(ShaderCompilerResult::ShaderCompileFailure),
                           ShaderCompilerLogger,
                           kError,
                           "Failed to link shader program: {}",
                           reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

        Slang::ComPtr<slang::IBlob> byteCodeBlob{nullptr};
        res = linkedProg->getEntryPointCode(0, 0, byteCodeBlob.writeRef(), diagnostics.writeRef());
        CRVM_LOG_RETURN_IF(SLANG_FAILED(res),
                           ResultError(ShaderCompilerResult::ShaderCompileFailure),
                           ShaderCompilerLogger,
                           kError,
                           "Failed to get shader byte code: {}",
                           reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

        const auto reflectRes = ReflectCompiledShader(linkedProg, byteCodeBlob, compiledShader);
        if (reflectRes != ShaderCompilerResult::Success) return ResultError(reflectRes);
    }

    return compiledShader;
}

static StageVariable::ScalarType GetScalarType(const slang::TypeReflection::ScalarType Type)
{
    switch (Type)
    {
    case slang::TypeReflection::None:
        return StageVariable::ScalarType::None;
    case slang::TypeReflection::Void:
        return StageVariable::ScalarType::Void;
    case slang::TypeReflection::Bool:
        return StageVariable::ScalarType::Bool;
    case slang::TypeReflection::Int32:
        return StageVariable::ScalarType::Int32;
    case slang::TypeReflection::UInt32:
        return StageVariable::ScalarType::Uint32;
    case slang::TypeReflection::Int64:
        return StageVariable::ScalarType::Int64;
    case slang::TypeReflection::UInt64:
        return StageVariable::ScalarType::Uint64;
    case slang::TypeReflection::Float16:
        return StageVariable::ScalarType::Float16;
    case slang::TypeReflection::Float32:
        return StageVariable::ScalarType::Float32;
    case slang::TypeReflection::Float64:
        return StageVariable::ScalarType::Float64;
    case slang::TypeReflection::Int8:
        return StageVariable::ScalarType::Int8;
    case slang::TypeReflection::UInt8:
        return StageVariable::ScalarType::Uint8;
    case slang::TypeReflection::Int16:
        return StageVariable::ScalarType::Int16;
    case slang::TypeReflection::UInt16:
        return StageVariable::ScalarType::Uint16;
    case slang::TypeReflection::IntPtr:
        return StageVariable::ScalarType::IntPtr;
    case slang::TypeReflection::UIntPtr:
        return StageVariable::ScalarType::UintPtr;
    default:
        CRVM_LOG(ShaderCompilerLogger, kError, "Unhandled scalar type");
        return StageVariable::ScalarType::None;
    }
}

static ShaderCompilerResult GetStageVariableRecurse(slang::VariableLayoutReflection* VarLayout,
                                                    const u32 ParentLocation,
                                                    const slang::ParameterCategory Category,
                                                    eastl::vector<StageVariable>& OutVariables)
{
    if (const char* semName = VarLayout->getSemanticName())
    {
        if (const eastl::string_view semNameView = semName; semNameView.starts_with("SV_"))
            return ShaderCompilerResult::Success;
    }

    const u32 location = ParentLocation + static_cast<u32>(VarLayout->getOffset(Category));

    slang::TypeLayoutReflection* typeLayout = VarLayout->getTypeLayout();
    switch (typeLayout->getKind())
    {
    case slang::TypeReflection::Kind::Struct:
    {
        const u32 fieldCount = typeLayout->getFieldCount();
        for (u32 i = 0; i < fieldCount; ++i)
        {
            auto res = GetStageVariableRecurse(typeLayout->getFieldByIndex(i), location, Category, OutVariables);
            if (res != ShaderCompilerResult::Success) return res;
        }
        break;
    }
    case slang::TypeReflection::Kind::Scalar:
        [[fallthrough]];
    case slang::TypeReflection::Kind::Vector:
        [[fallthrough]];
    case slang::TypeReflection::Kind::Matrix:
    {
        StageVariable var{};
        var.Name = VarLayout->getName();
        var.Location = location;
        var.Type = GetScalarType(typeLayout->getScalarType());
        var.Rows = static_cast<u8>(typeLayout->getRowCount());
        var.Columns = static_cast<u8>(typeLayout->getColumnCount());
        OutVariables.emplace_back(eastl::move(var));
        break;
    }
    default:
        CRVM_LOG(ShaderCompilerLogger, kError, "Unhandled variable kind");
        return ShaderCompilerResult::InternalError;
    }
    return ShaderCompilerResult::Success;
}

ShaderCompilerResult CompileContext::ReflectCompiledShader(const Slang::ComPtr<slang::IComponentType>& InLinked,
                                                           const Slang::ComPtr<slang::IBlob>& ByteCode,
                                                           CompiledShader& OutCompiled)
{
    Slang::ComPtr<slang::IBlob> diagnostics{};
    slang::ProgramLayout* programLayout = InLinked->getLayout(0, diagnostics.writeRef());
    CRVM_LOG_RETURN_IF(!programLayout,
                       ShaderCompilerResult::ShaderCompileFailure,
                       ShaderCompilerLogger,
                       kError,
                       "Failed to get shader layout: {}",
                       reinterpret_cast<const char*>(diagnostics->getBufferPointer()));

    const u32 entryPointCount = static_cast<u32>(programLayout->getEntryPointCount());
    CRVM_LOG_RETURN_IF(entryPointCount != 1,
                       ShaderCompilerResult::InternalError,
                       ShaderCompilerLogger,
                       kError,
                       "Unexpected entry point count: {} != 1",
                       entryPointCount);

    slang::EntryPointReflection* entryPoint = programLayout->getEntryPointByIndex(0);

    const char* entryPointName = entryPoint->getName();
    CompiledShaderEntryPoint compiledEntry{};
    compiledEntry.Name = entryPointName;
    compiledEntry.Stage = FromSlangType(entryPoint->getStage());

    //Shader Outputs
    if (compiledEntry.Stage == ShaderStageFlagBits::Vertex)
    {
        slang::VariableLayoutReflection* outVarLayout = entryPoint->getResultVarLayout();
        CRVM_LOG_RETURN_IF(!outVarLayout,
                           ShaderCompilerResult::InvalidShaderFile,
                           ShaderCompilerLogger,
                           kError,
                           "Vertex shader returns void. 'out' parameters are unsupported, use a return struct instead.")
        const auto res = GetStageVariableRecurse(outVarLayout, 0, slang::ParameterCategory::VaryingOutput, compiledEntry.Outputs);
        if (res != ShaderCompilerResult::Success) return res;
    }

    // Shader Inputs:
    if (compiledEntry.Stage == ShaderStageFlagBits::Fragment)
    {
        const u32 parameterCount = entryPoint->getParameterCount();
        for (u32 i = 0; i < parameterCount; ++i)
        {
            slang::VariableLayoutReflection* inVarLayout = entryPoint->getParameterByIndex(i);
            const auto res = GetStageVariableRecurse(inVarLayout, 0, slang::ParameterCategory::VaryingInput, compiledEntry.Inputs);
            if (res != ShaderCompilerResult::Success) return res;
        }
    }

    auto [it, success] = OutCompiled.EntryPoints.try_emplace(entryPointName, eastl::move(compiledEntry));
    CRVM_ASSERT(success);

    it->second.ByteCode.resize(ByteCode->getBufferSize());
    std::memcpy(it->second.ByteCode.data(), ByteCode->getBufferPointer(), ByteCode->getBufferSize());

    return ShaderCompilerResult::Success;
}
}
