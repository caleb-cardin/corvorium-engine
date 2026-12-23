// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "shaders/Bindless.hpp"

#include "EASTL/hash_map.h"
#include "EASTL/sort.h"
#include "EASTL/unique_ptr.h"
module Rendering:VulkanShaderCacheImpl;
import :VulkanShaderCache;
import :VulkanCore;

import std;

namespace Corvorium::Rendering::Vulkan {
static eastl::string MakeFileEntryKey(const eastl::string& File, const eastl::string& EntryPoint)
{
    return File + "." + EntryPoint;
}

VulkanShaderCache::~VulkanShaderCache()
{
    const vk::Device device = Core->GetDevice();
    for (auto& entry: ShaderObjects)
    {
        device.destroyShaderEXT(entry.second.Get());
    }
    for (const auto& kv : LinkedShaderPrograms)
    {
        for (const auto& handle : kv.second.Shaders)
        {
            device.destroyShaderEXT(handle);
        }
    }
    for (auto& pending: ShadersToDestroy)
    {
        for (const auto obj: pending)
        {
            device.destroyShaderEXT(obj);
        }
        pending.clear();
    }
}

ResultValue<VulkanShaderCache> VulkanShaderCache::Create(VulkanCore* InCore, const eastl::vector<eastl::string>& IncludePaths)
{
    namespace SC = ShaderCompiler;

    SC::Compiler::Initialize();

    CRVM_ASSERT(InCore);
    CRVM_ASSERT(SC::Compiler::IsInitialized());

    ShaderCompiler::EnvironmentSettings env{};
    env.SearchPaths = IncludePaths;
    SC::ResultValue<SC::CompileContext> result = SC::Compiler::CreateCompileContext(env);
    CRVM_LOG_RETURN_IF(!result.has_value(),
                       ResultError(RenderResult::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create shader compiler context.");

    return VulkanShaderCache{InCore, eastl::make_unique<SC::CompileContext>(eastl::move(result.value()))};
}

ResultValue<ShaderStageHandle> VulkanShaderCache::GetOrCreateShader(const eastl::string& File, const eastl::string& EntryPoint)
{
    ShaderCompiler::CompiledShader* compiledShader = GetOrLoadCompiledShader(File);
    CRVM_LOG_RETURN_IF(!compiledShader,
                       ResultError(RenderResult::ShaderCompilationFailure),
                       VulkanLogger,
                       kError,
                       "Failed to compile shader file: {}",
                       File.c_str());

    for (const auto& [name, entry]: compiledShader->EntryPoints)
    {
        if (EntryPoint == name)
        {
            return GetOrCreateShaderObject(File, name, entry);
        }
    }

    return ResultError(RenderResult::InternalError);
}

void VulkanShaderCache::DestroyShader(const ShaderStageHandle Handle)
{
    if (!ShaderObjects.contains(Handle)) return;
    const auto it = ShaderObjects.find(Handle);
    if (it->second.Dec() == 0)
    {
        ShaderHandles.erase(ShaderHandles.find(it->second.GetHandleKey().c_str()));
        ShadersToDestroy[Core->GetCurrentFrame()].emplace_back(it->second.Get());
        ShaderObjects.erase(it);
    }
}

static bool CheckVariableBoundary(const eastl::vector<ShaderCompiler::StageVariable>& Outputs,
                                  const eastl::vector<ShaderCompiler::StageVariable>& Inputs)
{
    for (const auto& [outputVar, inputVar]: std::views::zip(Outputs, Inputs))
    {
        const auto match = outputVar == inputVar;
        if (!match) return false;
    }
    return true;
}

ResultValue<ShaderProgramHandle> VulkanShaderCache::CreateShaderProgram(const ShaderProgramDesc& Desc)
{
    const RenderResult res = ValidateShaderProgram(Desc);
    if (res != RenderResult::Success) return ResultError(res);

    for (const auto& handle: eastl::span{&Desc.Vertex, ShaderStages::kMaxStages})
    {
        if (handle) ShaderObjects.find(handle)->second.Inc();
    }

    const auto [it, success] = ShaderPrograms.try_emplace(ShaderProgramHandle::New(), Desc);
    CRVM_ASSERT(success);

    return it->first;
}

ResultValue<ShaderProgramHandle> VulkanShaderCache::CreateShaderProgramFromFile(const eastl::string& File)
{
    ShaderCompiler::CompiledShader* compiledShader = GetOrLoadCompiledShader(File);
    CRVM_LOG_RETURN_IF(!compiledShader,
                       ResultError(RenderResult::ShaderCompilationFailure),
                       VulkanLogger,
                       kError,
                       "Failed to compile shader file: {}",
                       File.c_str());

    return CreateLinkedShaderProgram(*compiledShader);
}

void VulkanShaderCache::DestroyShaderProgram(const ShaderProgramHandle Program)
{
    if (ShaderPrograms.contains(Program))
    {
        const auto& descIt = ShaderPrograms.find(Program);

        for (const auto& handle: eastl::span{&descIt->second.Vertex, ShaderStages::kMaxStages})
        {
            if (handle) DestroyShader(handle); // does refcount check for us
        }
        ShaderPrograms.erase(descIt);
    }
    if (LinkedShaderPrograms.contains(Program))
    {
        const vk::Device device = Core->GetDevice();
        for (const auto& handle: LinkedShaderPrograms.find(Program)->second.Shaders)
        {
            ShadersToDestroy[Core->GetCurrentFrame()].emplace_back(handle);
        }
    }
}

ShaderStages VulkanShaderCache::GetShaderProgramStages(const ShaderProgramHandle Program) const
{
    ShaderStages stages{};
    if (ShaderPrograms.contains(Program))
    {
        for (const auto stage: eastl::span{&ShaderPrograms.find(Program)->second.Vertex, ShaderStages::kMaxStages})
        {
            if (stage)
            {
                CRVM_ASSERT(ShaderObjects.contains(stage));
                const auto& obj = ShaderObjects.find(stage)->second;
                stages.Shaders.emplace_back(obj.StageObj);
                stages.Stages.emplace_back(obj.Stage);
            }
        }
    }
    else if (LinkedShaderPrograms.contains(Program))
    {
        stages = LinkedShaderPrograms.find(Program)->second;
    }
    else return {};

    AddNullShaders(stages);

    return stages;
}

eastl::string VulkanShaderCache::ShaderObject::GetHandleKey() const
{
    return MakeFileEntryKey(File, EntryPointName);
}

ShaderCompiler::CompiledShader* VulkanShaderCache::GetOrLoadCompiledShader(const eastl::string& File)
{
    if (!CompiledShaders.contains(File.c_str()))
    {
        auto compiledShaderFile = DefaultCompileContext->CompileShader(File);
        if (!compiledShaderFile) return nullptr;

        auto [it, success] = CompiledShaders.try_emplace(File.c_str(), compiledShaderFile.value());
        CRVM_ASSERT(success);
    }

    return &CompiledShaders.find(File.c_str())->second;
}

static ResultValue<vk::ShaderStageFlags> GetNextPossibleShaderStages(const VulkanCore* Core, const vk::ShaderStageFlagBits Stage)
{
    const auto& config = Core->GetConfig();
    bool tesselationOn = config.DeviceFeatures.IsEnabled(Features::Features::TesselationShader);
    bool geometryOn = config.DeviceFeatures.IsEnabled(Features::Features::TesselationShader);
    switch (Stage)
    {
    case vk::ShaderStageFlagBits::eVertex:
    {
        vk::ShaderStageFlags flags = vk::ShaderStageFlagBits::eFragment;
        if (tesselationOn) flags |= vk::ShaderStageFlagBits::eTessellationControl;
        if (geometryOn) flags |= vk::ShaderStageFlagBits::eGeometry;
        return flags;
    }
    case vk::ShaderStageFlagBits::eTessellationControl:
        return vk::ShaderStageFlagBits::eTessellationEvaluation;

    case vk::ShaderStageFlagBits::eTessellationEvaluation:
    {
        vk::ShaderStageFlags flags = vk::ShaderStageFlagBits::eFragment;
        if (geometryOn) flags |= vk::ShaderStageFlagBits::eGeometry;
        return flags;
    }

    case vk::ShaderStageFlagBits::eGeometry:
        return vk::ShaderStageFlagBits::eFragment;

    case vk::ShaderStageFlagBits::eFragment:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eCompute:
        return vk::ShaderStageFlags{0};

    case vk::ShaderStageFlagBits::eTaskEXT:
        return vk::ShaderStageFlagBits::eMeshEXT;
    case vk::ShaderStageFlagBits::eMeshEXT:
        return vk::ShaderStageFlagBits::eFragment;

    case vk::ShaderStageFlagBits::eRaygenKHR:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eAnyHitKHR:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eClosestHitKHR:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eMissKHR:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eIntersectionKHR:
        [[fallthrough]];
    case vk::ShaderStageFlagBits::eCallableKHR:
        CRVM_LOG(VulkanLogger, kError, "Raytracing shaders not supported");
        return ResultError(RenderResult::NotSupported);
    default:
        CRVM_ASSERT_MSG(false, "Invalid shader stage");
        return ResultError(RenderResult::NotSupported);
    }
}

ResultValue<ShaderStageHandle> VulkanShaderCache::GetOrCreateShaderObject(const eastl::string& File,
                                                                          const char* EntryName,
                                                                          const ShaderCompiler::CompiledShaderEntryPoint& EntryPoint)
{
    if (ShaderHandles.contains(EntryName))
    {
        auto handle = ShaderHandles.find(EntryName)->second;
        CRVM_ASSERT(ShaderObjects.contains(handle));
        ShaderObjects.find(handle)->second.Inc();
        return handle;
    }

    vk::ShaderCreateInfoEXT createInfo{};
    createInfo.stage = Util::ToVulkanType(EntryPoint.Stage);
    CRVM_LOG_RETURN_IF(!(SupportedStages & createInfo.stage),
                       ResultError(RenderResult::NotSupported),
                       VulkanLogger,
                       kError,
                       "Shader stage type not supported");

    const auto stagesRes = GetNextPossibleShaderStages(Core, createInfo.stage);
    if (!stagesRes.has_value()) return {};
    createInfo.nextStage = stagesRes.value();
    createInfo.codeType = vk::ShaderCodeTypeEXT::eSpirv;
    createInfo.codeSize = EntryPoint.ByteCode.size();
    createInfo.pCode = EntryPoint.ByteCode.data();
    createInfo.pName = EntryName;
    createInfo.setLayoutCount = 1;
    createInfo.pSetLayouts = &GlobalDescriptorLayout;
    createInfo.pushConstantRangeCount = 1;
    createInfo.pPushConstantRanges = &GlobalPushRange;

    const vk::Device device = Core->GetDevice();
    auto res = device.createShaderEXT(createInfo);
    CRVM_LOG_RETURN_IF(!res.has_value(), {}, VulkanLogger, kError, "Shader object create failed");

    ShaderStageHandle handle = ShaderStageHandle::New();

    auto [it, success] = ShaderObjects.try_emplace(handle, ShaderObject{File, EntryName, eastl::move(res.value), createInfo.stage});
    CRVM_ASSERT(success);

    auto [it2, success2] = ShaderHandles.try_emplace(EntryName, handle);
    CRVM_ASSERT(success2);

    return handle;
}

ResultValue<ShaderProgramHandle> VulkanShaderCache::CreateLinkedShaderProgram(const ShaderCompiler::CompiledShader& Compiled)
{
    eastl::vector<const ShaderCompiler::CompiledShaderEntryPoint*> entryPoints{};
    entryPoints.reserve(Compiled.EntryPoints.size());

    for (auto& [key, value]: Compiled.EntryPoints)
    {
        entryPoints.emplace_back(&value);
    }

    eastl::sort(entryPoints.begin(),
                entryPoints.end(),
                [](const ShaderCompiler::CompiledShaderEntryPoint* A, const ShaderCompiler::CompiledShaderEntryPoint* B) {
                    return static_cast<u8>(A->Stage) < static_cast<u8>(B->Stage);
                });

    ShaderStages stagesStorage{};
    stagesStorage.Shaders.resize(entryPoints.size());
    stagesStorage.Stages.reserve(entryPoints.size());

    eastl::vector<vk::ShaderCreateInfoEXT> createInfos{};
    createInfos.reserve(entryPoints.size());
    vk::ShaderCreateInfoEXT* last = nullptr;
    for (const auto* entry: entryPoints)
    {
        vk::ShaderCreateInfoEXT& createInfo = createInfos.emplace_back();
        createInfo.flags = vk::ShaderCreateFlagBitsEXT::eLinkStage;
        createInfo.stage = Util::ToVulkanType(entry->Stage);
        createInfo.codeType = vk::ShaderCodeTypeEXT::eSpirv;
        createInfo.codeSize = entry->ByteCode.size();
        createInfo.pCode = entry->ByteCode.data();
        createInfo.pName = entry->Name.c_str();
        createInfo.setLayoutCount = 1;
        createInfo.pSetLayouts = &GlobalDescriptorLayout;
        createInfo.pushConstantRangeCount = 1;
        createInfo.pPushConstantRanges = &GlobalPushRange;

        stagesStorage.Stages.emplace_back(createInfo.stage);

        if (last)
        {
            last->nextStage = createInfo.stage;
        }
        last = &createInfo;
    }

    const vk::Device device = Core->GetDevice();
    const auto res = device.createShadersEXT(static_cast<u32>(createInfos.size()), createInfos.data(), nullptr, stagesStorage.Shaders.data());
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess, ResultError(RenderResult::InternalError), VulkanLogger, kError, "Failed to create linked shader program");

    const auto [it, success] = LinkedShaderPrograms.try_emplace(ShaderProgramHandle::New(), eastl::move(stagesStorage));
    CRVM_ASSERT(success);

    return it->first;
}

RenderResult VulkanShaderCache::ValidateShaderProgram(const ShaderProgramDesc& Desc) const
{
    const eastl::vector<ShaderCompiler::StageVariable>* pInputs{nullptr};
    const eastl::vector<ShaderCompiler::StageVariable>* pOutputs{nullptr};

    if (Desc.Vertex && ShaderObjects.contains(Desc.Vertex))
    {
        const ShaderObject& obj = ShaderObjects.find(Desc.Vertex)->second;
        const ShaderCompiler::CompiledShader& compiled = CompiledShaders.find(obj.File.c_str())->second;
        pOutputs = &compiled.EntryPoints.find(obj.GetHandleKey().c_str())->second.Outputs;
    }
    else { return RenderResult::InvalidParameters; }

    // TODO : Tesselation & Geometry shader input/output verification
    CRVM_LOG_RETURN_IF(Desc.TessDomain || Desc.TessHull || Desc.Geometry,
                       RenderResult::NotSupported,
                       VulkanLogger,
                       kError,
                       "Tesselation & Geometry shaders unsupported");

    if (Desc.Fragment)
    {
        CRVM_LOG_RETURN_IF(!ShaderObjects.contains(Desc.Fragment),
                           RenderResult::ResourceNotFound,
                           VulkanLogger,
                           kError,
                           "Attempting to create shader program with unknown fragment shader")
        const ShaderObject& obj = ShaderObjects.find(Desc.Fragment)->second;
        const ShaderCompiler::CompiledShader& compiled = CompiledShaders.find(obj.File.c_str())->second;
        const auto& inputs = compiled.EntryPoints.find(obj.GetHandleKey().c_str())->second.Inputs;
        const bool boundaryOk = CheckVariableBoundary(*pOutputs, inputs);
        CRVM_LOG_RETURN_IF(!boundaryOk,
                           RenderResult::ShaderInterfaceMismatch,
                           VulkanLogger,
                           kError,
                           "Attempted to create shader program with stage interface mismatch.");
    }

    return RenderResult::Success;
}

void VulkanShaderCache::AddNullShaders(ShaderStages& Stages) const
{
    const auto& features = Core->GetConfig().DeviceFeatures;

    vk::ShaderStageFlags containedStages{};
    for (const auto bit : Stages.Stages)
    {
        containedStages |= bit;
    }

    auto addNullStage = [&](vk::ShaderStageFlagBits StageBit) {
        Stages.Shaders.emplace_back(vk::ShaderEXT{});
        Stages.Stages.emplace_back(StageBit);
    };


    if (features.IsEnabled(Features::Features::TesselationShader))
    {
        if (!(containedStages & vk::ShaderStageFlagBits::eTessellationControl)) addNullStage(vk::ShaderStageFlagBits::eTessellationControl);
        if (!(containedStages & vk::ShaderStageFlagBits::eTessellationEvaluation)) addNullStage(vk::ShaderStageFlagBits::eTessellationEvaluation);
    }

    if (features.IsEnabled(Features::Features::GeometryShader))
    {
        if (!(containedStages & vk::ShaderStageFlagBits::eGeometry)) addNullStage(vk::ShaderStageFlagBits::eGeometry);
    }

    if (features.IsEnabled(Features::Features::TaskShader))
    {
        if (!(containedStages & vk::ShaderStageFlagBits::eTaskEXT)) addNullStage(vk::ShaderStageFlagBits::eTaskEXT);
    }
    if (features.IsEnabled(Features::Features::MeshShader))
    {
        if (!(containedStages & vk::ShaderStageFlagBits::eMeshEXT)) addNullStage(vk::ShaderStageFlagBits::eMeshEXT);
    }
}

VulkanShaderCache::VulkanShaderCache(VulkanCore* InCore, eastl::unique_ptr<ShaderCompiler::CompileContext>&& CompileContext)
    : Core{InCore}
    , DefaultCompileContext{eastl::move(CompileContext)}
{
    const auto& config = Core->GetConfig();

    if (config.DeviceFeatures.IsEnabled(Features::Features::TesselationShader))
        SupportedStages |= vk::ShaderStageFlagBits::eTessellationControl | vk::ShaderStageFlagBits::eTessellationEvaluation;
    if (config.DeviceFeatures.IsEnabled(Features::Features::GeometryShader))
        SupportedStages |= vk::ShaderStageFlagBits::eGeometry;
    if (config.DeviceFeatures.IsEnabled(Features::Features::RayTracingPipeline))
        SupportedStages |= vk::ShaderStageFlagBits::eRaygenKHR
                        |  vk::ShaderStageFlagBits::eIntersectionKHR
                        |  vk::ShaderStageFlagBits::eAnyHitKHR
                        |  vk::ShaderStageFlagBits::eClosestHitKHR
                        |  vk::ShaderStageFlagBits::eMissKHR
                        |  vk::ShaderStageFlagBits::eCallableKHR;
    if (config.DeviceFeatures.IsEnabled(Features::Features::TaskShader))
        SupportedStages |= vk::ShaderStageFlagBits::eTaskEXT;
    if (config.DeviceFeatures.IsEnabled(Features::Features::MeshShader))
        SupportedStages |= vk::ShaderStageFlagBits::eMeshEXT;

    GlobalDescriptorLayout = Core->GetBindlessManager()->GetDescriptorSetLayout();
    GlobalPushRange = Core->GetBindlessManager()->GetPushConstantRange();
}
}
