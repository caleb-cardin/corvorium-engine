// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "shaders/shared/Bindless.slangh"

#include "EASTL/array.h"

module Rendering:VulkanResourceManagerImpl;
import :VulkanResourceManager;
import :VulkanCore;
import :VulkanUtils;

import vulkan;

namespace Corvorium::Rendering::Vulkan {
static u32 BindlessCountForResource(const VulkanConfig& Config, const Shader::BindlessDesc& Desc)
{
    // TODO Bindless : Find a better way of allocating resource limits between types that share a budget
    switch (Desc.Type)
    {
    case Shader::BindlessResourceType::Texture2D:
    {
        if (Desc.Access == Shader::BindlessResourceAccess::Read)
        {
            return Config.Bindless.SampledImageCount / 3;
        }
        else
        {
            return Config.Bindless.StorageImageCount;
        }
    }
    case Shader::BindlessResourceType::Texture3D:
        return Config.Bindless.SampledImageCount / 3;
    case Shader::BindlessResourceType::TextureCube:
        return Config.Bindless.SampledImageCount / 3;
    case Shader::BindlessResourceType::Sampler:
        return Config.Bindless.SamplerCount / 2;
    default:
        return 0;
    }
}

static vk::DescriptorType ToVulkanDescriptor(const Shader::BindlessDesc& Desc)
{
    switch (Desc.Type)
    {
    case Shader::BindlessResourceType::Texture2D:
    {
        if (Desc.Access == Shader::BindlessResourceAccess::Read) return vk::DescriptorType::eSampledImage;
        if (Desc.Access == Shader::BindlessResourceAccess::ReadWrite) return vk::DescriptorType::eStorageImage;
    }
    case Shader::BindlessResourceType::Texture3D:
        return vk::DescriptorType::eSampledImage;
    case Shader::BindlessResourceType::TextureCube:
        return vk::DescriptorType::eSampledImage;
    case Shader::BindlessResourceType::Sampler:
        return vk::DescriptorType::eSampler;
    default: break;
    }
    CRVM_ASSERT(!"Unhandled Shader::BindlessResourceType");
    return vk::DescriptorType{};
}

ResultValue<BindlessResources> VulkanResourceManager::CreateBindlessResources(vk::Device Device, const VulkanConfig& Config)
{
    eastl::array<vk::DescriptorSetLayoutBinding, Shader::kBindlessArraySize> bindings{};
    eastl::array<vk::DescriptorBindingFlags, Shader::kBindlessArraySize> flags{};

    for (u32 i = 0; i < Shader::kBindlessArraySize; ++i)
    {
        vk::DescriptorSetLayoutBinding& b = bindings[i];
        b.binding = Shader::kBindlessArray[i].Binding;
        b.descriptorType = ToVulkanDescriptor(Shader::kBindlessArray[i]);
        b.descriptorCount = BindlessCountForResource(Config, Shader::kBindlessArray[i]);
        b.stageFlags = vk::ShaderStageFlagBits::eAll;
        flags[i] = vk::DescriptorBindingFlagBits::ePartiallyBound
                   | vk::DescriptorBindingFlagBits::eUpdateAfterBind
                   | vk::DescriptorBindingFlagBits::eUpdateUnusedWhilePending;
    }

    vk::DescriptorSetLayoutBindingFlagsCreateInfo flagInfo{};
    flagInfo.bindingCount = Shader::kBindlessArraySize;
    flagInfo.pBindingFlags = flags.data();

    vk::DescriptorSetLayoutCreateInfo info{};
    info.pNext = &flagInfo;
    info.bindingCount = Shader::kBindlessArraySize;
    info.pBindings = bindings.data();
    info.flags = vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool;

    BindlessResources resources{};
    vk::Result res = Device.createDescriptorSetLayout(&info, nullptr, &resources.DescriptorSetLayout);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess,
                       ResultError(RenderError::InitializationFailed),
                       VulkanLogger,
                       kError,
                       "Failed to create bindless descriptor layout.");

    resources.PushConstantRange.stageFlags = vk::ShaderStageFlagBits::eAll;
    resources.PushConstantRange.offset = 0;
    resources.PushConstantRange.size = sizeof(Shader::PushData);

    vk::PipelineLayoutCreateInfo pipelineInfo{};
    pipelineInfo.setLayoutCount = 1;
    pipelineInfo.pSetLayouts = &resources.DescriptorSetLayout;
    pipelineInfo.pushConstantRangeCount = 1;
    pipelineInfo.pPushConstantRanges = &resources.PushConstantRange;

    res = Device.createPipelineLayout(&pipelineInfo, nullptr, &resources.PipelineLayout);
    CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess,
                       [&]() {Device.destroyDescriptorSetLayout(resources.DescriptorSetLayout); return ResultError(RenderError::InitializationFailed);}(),
                       VulkanLogger,
                       kError,
                       "Failed to create bindless descriptor layout.");

    return resources;
}
}
