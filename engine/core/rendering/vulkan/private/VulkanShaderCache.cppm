// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "EASTL/array.h"
#include "EASTL/unique_ptr.h"

#include "shaders/shared/Bindless.slangh"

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

ResultValue<VulkanShaderCache> VulkanShaderCache::Create(vk::Device InDevice,
                                                         FileSystem::IFileProvider* InFileProvider,
                                                         const eastl::vector<eastl::string>& IncludePaths)
{
    namespace SC = ShaderCompiler;

    SC::ShaderCompiler::Initialize();

    CRVM_ASSERT(InDevice);
    CRVM_ASSERT(InFileProvider);
    CRVM_ASSERT(SC::ShaderCompiler::IsInitialized());

    ShaderCompiler::EnvironmentSettings Env{};
    for (const auto& vPath: IncludePaths)
    {
        auto resultPath = InFileProvider->ResolveVirtualPath(vPath);
        CRVM_LOG_CONTINUE_IF(!resultPath.has_value(), VulkanLogger, kWarning, "Shader cache ignoring search path: {}", vPath.c_str());
        Env.SearchPaths.emplace_back(eastl::move(resultPath.value()));
    }
    SC::ResultValue<SC::CompileContext> result = SC::ShaderCompiler::CreateCompileContext(Env);
    CRVM_LOG_RETURN_IF(!result.has_value(),
                       ResultError(RenderError::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create shader compiler context.");

    return VulkanShaderCache{InDevice, InFileProvider, eastl::make_unique<SC::CompileContext>(eastl::move(result.value()))};
}

VulkanShaderCache::VulkanShaderCache(vk::Device InDevice,
                                     FileSystem::IFileProvider* InFileProvider,
                                     eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext)
    : Device{InDevice}
    , FileProvider{InFileProvider}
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
    FileSystem::ResultValue<eastl::string> fileResult = FileProvider->ResolveVirtualPath(ShaderPath);
    CRVM_LOG_RETURN_IF(!fileResult.has_value(), ResultError(RenderError::ResourceNotFound), VulkanLogger, kError, "Failed to find shader.");
    SC::ResultValue<SC::ShaderProgram> result = CompileContext->Compile(fileResult.value());
    CRVM_LOG_RETURN_IF(!fileResult.has_value(),
                       ResultError(RenderError::ShaderCompilationFailure),
                       VulkanLogger,
                       kError,
                       "Failed to compile shader.");

    SC::ShaderProgram& program = result.value();

    vk::ShaderModuleCreateInfo shaderInfo;
    shaderInfo.codeSize = static_cast<size_t>(program.GetByteCode().size());
    shaderInfo.pCode = program.GetByteCode().data();

    vk::ResultValue<vk::ShaderModule> moduleResult = Device.createShaderModule(shaderInfo);
    CRVM_LOG_RETURN_IF(!fileResult.has_value(),
                       ResultError(RenderError::ShaderCompilationFailure),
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
    return &shaderElement.second;
}

const VulkanShader* VulkanShaderCache::GetShader(ShaderHandle Shader)
{
    if (HandleToShaderMap.contains(Shader))
    {
        return &HandleToShaderMap[Shader];
    }
    return nullptr;
}


void VulkanShaderCache::TeardownShader(VulkanShader& Shader)
{
    if (Shader.Module) Device.destroyShaderModule(Shader.Module);
}
}
