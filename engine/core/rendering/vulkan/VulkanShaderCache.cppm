// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "EASTL/string_hash_map.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"
#include "EASTL/vector_map.h"

module Rendering:VulkanShaderCache;

import RenderingCommon;
import ShaderCompiler;
import OS;

import :Types;
import :VulkanUtils;

import vulkan;

// Slang shader files are considered to always consists of set of shaders composing complete pipelines.

// TODO bindless refactor

namespace Corvorium::Rendering::Vulkan {

class VulkanCore;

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

    static ResultValue<VulkanShaderCache> Create(vk::Device InDevice,
                                                 FileSystem::IFileProvider* InFileProvider,
                                                 const eastl::vector<eastl::string>& IncludePaths);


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

    vk::DescriptorSetLayout BindlessGlobalDescriptorLayout{};
    vk::PushConstantRange BindlessPushConstantRange{};

    VulkanShaderCache(vk::Device InDevice,
                      FileSystem::IFileProvider* InFileProvider,
                      eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext);

    void CreateDescriptorData(const eastl::vector<Rendering::ShaderBindingEntry>& Bindings,
                              eastl::vector<vk::DescriptorSetLayout>& OutLayouts);
    void CreateDescriptorMappings(const eastl::vector<Rendering::ShaderBindingEntry>& Bindings,
                                  eastl::string_hash_map<ShaderBindingEntry>& BindingMap);

    void TeardownShader(VulkanShader& Shader);
};
}
