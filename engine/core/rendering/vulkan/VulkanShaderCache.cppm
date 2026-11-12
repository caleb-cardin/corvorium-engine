// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/string_hash_map.h"
#include "EASTL/string.h"
#include "EASTL/optional.h"
#include "EASTL/sort.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"
#include "EASTL/vector_map.h"

module Rendering:VulkanShaderCache;
import vulkan;
import RenderingCommon;
import ShaderCompiler;
import OS;
import :Types;
import :VulkanUtils;

// Slang shader files are considered to always consists of set of shaders composing complete pipelines.

// TODO bindless refactor

namespace Corvorium::Rendering::Vulkan {
struct VulkanShader {
    VulkanShader() = default;
    VulkanShader(const VulkanShader& Other) = delete;
    VulkanShader(VulkanShader&& Other) noexcept = default;
    auto operator=(const VulkanShader& Other) -> VulkanShader& = delete;
    auto operator=(VulkanShader&& Other) noexcept -> VulkanShader& = default;

    struct EntryPoint {
        eastl::string Name;
        ShaderStageFlagBits Stage;
    };

    ShaderHandle Handle{};
    eastl::vector<EntryPoint> EntryPoints{};
    Auto<vk::ShaderModule> Module{nullptr};
    Auto<vk::PipelineLayout> Layout{nullptr};
    Auto<vk::DescriptorSetLayout> DescriptorLayout{nullptr};
    eastl::vector<vk::PushConstantRange> PushConstantRanges{};
};

class VulkanShaderCache {
    using DescriptorBindingKey = eastl::vector;

public:
    VulkanShaderCache() = delete;
    VulkanShaderCache(const VulkanShaderCache&) = delete;
    VulkanShaderCache(VulkanShaderCache&&) = default;
    VulkanShaderCache& operator=(const VulkanShaderCache&) noexcept = delete;
    VulkanShaderCache& operator=(VulkanShaderCache&&) noexcept = default;
    ~VulkanShaderCache();

    static ResultValue<VulkanShaderCache> Create(vk::Device InDevice, FileSystem::IFileProvider* InFileProvider, const eastl::vector<eastl::string>& IncludePaths);


    [[nodiscard]] ShaderCompiler::CompileContext* GetDefaultCompileContext() const { return DefaultCompileContext.get(); }

    ResultValue<const VulkanShader*> GetOrCreateShader(const eastl::string& ShaderPath,
                                                       const ShaderCompiler::CompileContext* Context = nullptr);
    const VulkanShader* GetShader(ShaderHandle Shader);

private:
    vk::Device Device{nullptr};
    FileSystem::IFileProvider* FileProvider{nullptr};
    eastl::unique_ptr<ShaderCompiler::CompileContext> DefaultCompileContext{nullptr};

    eastl::string_hash_map<ShaderHandle> FileToHandleMap{};
    eastl::vector_map<ShaderHandle, VulkanShader> HandleToShaderMap{};

    VulkanShaderCache(vk::Device InDevice, FileSystem::IFileProvider* InFileProvider, eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext);

    void CreateDescriptorData(const eastl::vector<Rendering::ShaderBindingEntry>& Bindings,
                              eastl::vector<vk::DescriptorSetLayout>& OutLayouts);
    void CreateDescriptorMappings(const eastl::vector<Rendering::ShaderBindingEntry>& Bindings,
                                  eastl::string_hash_map<ShaderBindingEntry>& BindingMap);

    void TeardownShader(VulkanShader& Shader);
};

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
    for (const auto& vPath : IncludePaths)
    {
        auto resultPath = InFileProvider->ResolveVirtualPath(vPath);
        CRVM_LOG_CONTINUE_IF(!resultPath.has_value(), VulkanLogger, kWarning, "Shader cache ignoring search path: {}", vPath.c_str());
        Env.SearchPaths.emplace_back(eastl::move(resultPath.value()));
    }
    SC::ResultValue<SC::CompileContext> result = SC::ShaderCompiler::CreateCompileContext(Env);
    CRVM_LOG_RETURN_IF(!result.has_value(), ResultError(RenderError::InitializationFailed), VulkanLogger, kError, "Failed to create shader compiler context.");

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
    shader.Handle = ShaderHandle::New();
    shader.Module = moduleResult.value;

    shader.EntryPoints.reserve(program.GetReflection().EntryPoints.size());
    for (const auto& entry : program.GetReflection().EntryPoints)
    {
        shader.EntryPoints.emplace_back(VulkanShader::EntryPoint{entry.Name, entry.Stage});
    }

    //CreateDescriptorData(program.GetReflection().BindingEntries, shader.DescriptorLayouts);

    shader.PushConstantRanges.reserve(program.GetReflection().PushConstants.size());
    for (const auto& pushConstant: program.GetReflection().PushConstants)
    {
        shader.PushConstantRanges.emplace_back(Util::ToVulkanType(pushConstant.Stage), pushConstant.Offset, pushConstant.Size);
    }

    vk::PipelineLayoutCreateInfo info{};
    // info.setLayoutCount = static_cast<u32>(shader.DescriptorLayouts.size());
    // info.pSetLayouts = shader.DescriptorLayouts.data();
    info.pushConstantRangeCount = static_cast<u32>(shader.PushConstantRanges.size());
    info.pPushConstantRanges = shader.PushConstantRanges.data();

    vk::ResultValue pipelineLayoutResult = Device.createPipelineLayout(info);
    if (!result.has_value())
    {
        TeardownShader(shader);
        return ResultError(RenderError::InitializationFailed);
    }
    shader.Layout = pipelineLayoutResult.value;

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

void VulkanShaderCache::CreateDescriptorData(const eastl::vector<ShaderBindingEntry>& Bindings,
                                             eastl::vector<vk::DescriptorSetLayout>& OutLayouts)
{
    if (Bindings.empty()) return;
    u32 setCount = Bindings.back().Set + 1;

    eastl::vector<eastl::vector<vk::DescriptorSetLayoutBinding>> bindings{};
    bindings.resize(setCount);
    for (const auto& bindingInfo: Bindings)
    {
        auto& layoutBindings = bindings[bindingInfo.Set];

        vk::DescriptorSetLayoutBinding& newBinding = layoutBindings.emplace_back();
        newBinding.binding = bindingInfo.Binding;
        CRVM_ASSERT_MSG(bindingInfo.Count.has_value(), "Unbounded shader resource binding count unsupported."); // Here
        newBinding.descriptorCount = bindingInfo.Count.value();
        newBinding.descriptorType = Util::ToVulkanType(bindingInfo.Type);
        newBinding.stageFlags = Util::ToVulkanType(bindingInfo.Stage);
    }

    for (u32 setIndex = 0; setIndex < setCount; ++setIndex)
    {
        vk::DescriptorSetLayoutCreateInfo setLayoutInfo;
        setLayoutInfo.bindingCount = static_cast<u32>(bindings[setIndex].size());
        setLayoutInfo.pBindings = bindings[setIndex].data();

        auto result = Device.createDescriptorSetLayout(setLayoutInfo);
        CRVM_LOG_RETURN_IF(!result.has_value(), /*void*/;, VulkanLogger, kError, "Failed to create shader descriptors.");
        OutLayouts.emplace_back(result.value);
    }
}

void VulkanShaderCache::CreateDescriptorMappings(const eastl::vector<ShaderBindingEntry>& Bindings,
                                                 eastl::string_hash_map<ShaderBindingEntry>& BindingMap)
{
    for (const auto& bind : Bindings)
    {
        ShaderBindingEntry newBind = bind;
        auto [it, success] = BindingMap.try_emplace(newBind.Name.c_str(), eastl::move(newBind));
        CRVM_ASSERT(success);
    }
}

void VulkanShaderCache::TeardownShader(VulkanShader& Shader)
{
    if (Shader.Module) Device.destroyShaderModule(Shader.Module);
    if (Shader.Layout) Device.destroyPipelineLayout(Shader.Layout);
    Device.destroyDescriptorSetLayout(Shader.DescriptorLayout);
    Shader.PushConstantRanges.clear();
}
}
