// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include <utility>

#include "EASTL/array.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/string_hash_map.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

module Rendering:VulkanShaderCache;
import :Types;
import :VulkanUtils;

import RenderingCommon;
import ShaderCompiler;

import vulkan;

namespace Corvorium::Rendering::Vulkan {
class VulkanCore;

struct ShaderKey {
    eastl::string File;
    eastl::string EntryPoint;
};

struct ShaderStages {
    static constexpr u32 kMaxStages = 7;
    using ShaderStageVector = eastl::fixed_vector<vk::ShaderEXT, kMaxStages, false>;
    using ShaderStageBits = eastl::fixed_vector<vk::ShaderStageFlagBits, kMaxStages, false>;
    ShaderStageVector Shaders{};
    ShaderStageBits Stages{};
};

class VulkanShaderCache {
public:
    VulkanShaderCache() = delete;

    VulkanShaderCache(const VulkanShaderCache&) = delete;
    VulkanShaderCache& operator=(const VulkanShaderCache&) noexcept = delete;

    VulkanShaderCache(VulkanShaderCache&&) noexcept = default;
    VulkanShaderCache& operator=(VulkanShaderCache&&) noexcept = default;
    ~VulkanShaderCache();

    static ResultValue<VulkanShaderCache> Create(VulkanCore* InCore, const eastl::vector<eastl::string>& IncludePaths);

    [[nodiscard]] ResultValue<ShaderStageHandle> GetOrCreateShader(const eastl::string& File, const eastl::string& EntryPoint);
    void DestroyShader(ShaderStageHandle Handle);

    [[nodiscard]] ResultValue<ShaderProgramHandle> CreateShaderProgram(const ShaderProgramDesc& Desc);
    [[nodiscard]] ResultValue<ShaderProgramHandle> CreateShaderProgramFromFile(const eastl::string& File);
    void DestroyShaderProgram(ShaderProgramHandle Program);

    [[nodiscard]] ShaderStages GetShaderProgramStages(ShaderProgramHandle Program) const;

private:
    class ShaderObject {
    public:
        ShaderObject() = default;
        ~ShaderObject() = default;

        [[nodiscard]] vk::ShaderEXT Get() const {return StageObj;}

        [[nodiscard]] eastl::string GetHandleKey() const;

        void Inc() {++RefCount;}
        [[nodiscard]] u64 Dec() {return --RefCount;}

    private:
        friend class VulkanShaderCache;

        eastl::string File{};
        eastl::string EntryPointName{};
        vk::ShaderEXT StageObj{};
        u64 RefCount{0};
        vk::ShaderStageFlagBits Stage;

        ShaderObject(eastl::string FileName, eastl::string EntryName, const vk::ShaderEXT ShaderExt, vk::ShaderStageFlagBits ShaderStage)
            : File{std::move(FileName)}
            , EntryPointName{std::move(EntryName)}
            , StageObj{ShaderExt}
            , RefCount{1}
            , Stage{ShaderStage}
        {
        }
    };

    VulkanCore* Core{nullptr};
    eastl::unique_ptr<ShaderCompiler::CompileContext> DefaultCompileContext{nullptr};
    vk::ShaderStageFlags SupportedStages{vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment | vk::ShaderStageFlagBits::eCompute};

    eastl::string_hash_map<ShaderCompiler::CompiledShader> CompiledShaders{};
    eastl::string_hash_map<ShaderStageHandle> ShaderHandles{};
    eastl::hash_map<ShaderStageHandle, ShaderObject, HandleHash> ShaderObjects{};

    eastl::hash_map<ShaderProgramHandle, ShaderProgramDesc, HandleHash> ShaderPrograms{};
    eastl::hash_map<ShaderProgramHandle, ShaderStages, HandleHash> LinkedShaderPrograms{};

    eastl::array<eastl::vector<vk::ShaderEXT>, kMaxFramesInFlight> ShadersToDestroy{};

    vk::DescriptorSetLayout GlobalDescriptorLayout{};
    vk::PushConstantRange GlobalPushRange{};

    VulkanShaderCache(VulkanCore* InCore, eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext);

    [[nodiscard]] ShaderCompiler::CompiledShader* GetOrLoadCompiledShader(const eastl::string& File);
    [[nodiscard]] ResultValue<ShaderStageHandle> GetOrCreateShaderObject(const eastl::string& File, const char* EntryName, const ShaderCompiler::CompiledShaderEntryPoint& EntryPoint);
    [[nodiscard]] ResultValue<ShaderProgramHandle> CreateLinkedShaderProgram(const ShaderCompiler::CompiledShader& Compiled);

    [[nodiscard]] RenderResult ValidateShaderProgram(const ShaderProgramDesc& Desc) const;
    void AddNullShaders(ShaderStages& Stages) const;

    [[nodiscard]] ShaderCompiler::CompileContext* GetDefaultCompileContext() const { return DefaultCompileContext.get(); }

};
}
