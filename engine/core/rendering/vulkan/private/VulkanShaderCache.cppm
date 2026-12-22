// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/array.h"
#include "EASTL/unique_ptr.h"

#include "shaders/Bindless.hpp"

module Rendering:VulkanShaderCacheImpl;
import :VulkanShaderCache;
import :VulkanCore;

namespace Corvorium::Rendering::Vulkan {

VulkanShaderCache::~VulkanShaderCache()
{
    for (auto& entry: HandleToShaderMap)
    {
        TeardownShader(entry.second);
    }
}

ResultValue<VulkanShaderCache> VulkanShaderCache::Create(vk::Device InDevice, const eastl::vector<eastl::string>& IncludePaths)
{
    namespace SC = ShaderCompiler;

    SC::Compiler::Initialize();

    CRVM_ASSERT(InDevice);
    CRVM_ASSERT(SC::Compiler::IsInitialized());

    ShaderCompiler::EnvironmentSettings Env{};
    Env.SearchPaths = IncludePaths;
    SC::ResultValue<SC::CompileContext> result = SC::Compiler::CreateCompileContext(Env);
    CRVM_LOG_RETURN_IF(!result.has_value(),
                       ResultError(RenderResult::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create shader compiler context.");

    return VulkanShaderCache{InDevice, eastl::make_unique<SC::CompileContext>(eastl::move(result.value()))};
}

VulkanShaderCache::VulkanShaderCache(vk::Device InDevice, eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext)
    : Device{InDevice}
    , DefaultCompileContext{eastl::move(CompileContext)}
{

}

ResultValue<const VulkanShader*> VulkanShaderCache::GetOrCreateShader(const eastl::string& ShaderPath,
                                                                      const ShaderCompiler::CompileContext* CompileContext)
{
    if (FileToHandleMap.contains(ShaderPath.c_str()))
    {
        ShaderHandle handle = FileToHandleMap[ShaderPath.c_str()];
        CRVM_ASSERT(handle);
        return GetShader(handle);
    }

    if (!CompileContext)
    {
        CompileContext = GetDefaultCompileContext();
    }

    namespace SC = ShaderCompiler;

    SC::ResultValue<SC::ShaderProgram> result = CompileContext->Compile(ShaderPath);
    CRVM_LOG_RETURN_IF(!result.has_value(),
                       ResultError(RenderResult::ShaderCompilationFailure),
                       VulkanLogger,
                       kError,
                       "Failed to compile shader.");

    SC::ShaderProgram& program = result.value();

    vk::ShaderModuleCreateInfo shaderInfo;
    shaderInfo.codeSize = static_cast<size_t>(program.GetByteCode().size());
    shaderInfo.pCode = program.GetByteCode().data();

    vk::ResultValue<vk::ShaderModule> moduleResult = Device.createShaderModule(shaderInfo);
    CRVM_LOG_RETURN_IF(!moduleResult.has_value(),
                       ResultError(RenderResult::ShaderCompilationFailure),
                       VulkanLogger,
                       kError,
                       "Failed to create shader module.");

    VulkanShader shader{};
    shader.Module = moduleResult.value;

    shader.EntryPoints.reserve(program.GetReflection().EntryPoints.size());
    for (const auto& entry: program.GetReflection().EntryPoints)
    {
        shader.EntryPoints.emplace_back(VulkanShader::EntryPoint{entry.Name, entry.Stage});
    }

    shader.Handle = ShaderHandle::New();
    const auto& shaderElement = HandleToShaderMap.emplace_back_unsorted(shader.Handle, eastl::move(shader));
    FileToHandleMap.emplace(ShaderPath.c_str(), shader.Handle);
    return &shaderElement.second;
}

const VulkanShader* VulkanShaderCache::GetShader(const ShaderHandle Shader)
{
    if (HandleToShaderMap.contains(Shader))
    {
        return &HandleToShaderMap[Shader];
    }
    return nullptr;
}

void VulkanShaderCache::DestroyShader(const ShaderHandle Shader)
{
    if (!HandleToShaderMap.contains(Shader)) return;

    auto it = HandleToShaderMap.find(Shader);
    Device.destroyShaderModule(it->second.Module);
    HandleToShaderMap.erase(it);

    auto fileIt = eastl::find_if(FileToHandleMap.begin(), FileToHandleMap.end(), [Shader](const eastl::string_hash_map<ShaderHandle>::value_type& kv) {
        return kv.second == Shader;
    });
    FileToHandleMap.erase(fileIt);
}


void VulkanShaderCache::TeardownShader(VulkanShader& Shader)
{
    if (Shader.Module) Device.destroyShaderModule(Shader.Module);
}
}
