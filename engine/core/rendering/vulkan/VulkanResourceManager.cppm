// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module Rendering:VulkanResourceManager;
import :Types;

import vulkan;

namespace Corvorium::Rendering::Vulkan {

class VulkanConfig;


struct BindlessResources {
    vk::DescriptorSetLayout DescriptorSetLayout;
    vk::PushConstantRange PushConstantRange;
    vk::PipelineLayout PipelineLayout;
};

class VulkanResourceManager {
public:
    static ResultValue<BindlessResources> CreateBindlessResources(vk::Device Device, const VulkanConfig& Config);
private:

};

}

