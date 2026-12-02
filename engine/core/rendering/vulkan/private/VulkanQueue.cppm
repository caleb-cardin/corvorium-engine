// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Logging.hpp"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"
module Rendering:VulkanQueueImpl;
import :VulkanQueue;

import Logging;

namespace Corvorium::Rendering::Vulkan {
inline QueueRoleFlags FromVulkanType(vk::QueueFlags Flags)
{
    QueueRoleFlags outFlags{};
    if (Flags & vk::QueueFlagBits::eGraphics) outFlags |= QueueRoleFlagBits::Graphics;
    if (Flags & vk::QueueFlagBits::eCompute) outFlags |= QueueRoleFlagBits::Compute;
    if (Flags & vk::QueueFlagBits::eTransfer) outFlags |= QueueRoleFlagBits::Transfer;
    return outFlags;
}

ResultValue<QueueManager> QueueManager::Create(vk::PhysicalDevice PhysDevice,
                                               vk::SurfaceKHR Surface,
                                               eastl::vector<vk::DeviceQueueCreateInfo>& OutQueueCreateInfos)
{
    u32 nQueueFamilies = 0;
    PhysDevice.getQueueFamilyProperties(&nQueueFamilies, nullptr);
    eastl::vector<vk::QueueFamilyProperties> props{nQueueFamilies, vk::QueueFamilyProperties{}};
    PhysDevice.getQueueFamilyProperties(&nQueueFamilies, props.data());

    bool graphicsFound = false;
    bool computeFound = false;
    bool transferFound = false;
    bool presentFound = false;

    eastl::array<u32, kRoleCount> roleFamilies{};
    eastl::array<QueueRoleFlags, kRoleCount> roleFlags{};

    for (u32 i = 0; const auto& prop: props)
    {
        if (!graphicsFound && prop.queueFlags & vk::QueueFlagBits::eGraphics)
        {
            graphicsFound = true;
            roleFamilies[u32(QueueRole::Graphics)] = i;
            if (!transferFound && prop.queueFlags & vk::QueueFlagBits::eTransfer)
            {
                roleFamilies[u32(QueueRole::Transfer)] = i;
            }
            if (!computeFound && prop.queueFlags & vk::QueueFlagBits::eCompute)
            {
                roleFamilies[u32(QueueRole::Compute)] = i;
            }
            roleFlags[u32(QueueRole::Graphics)] = FromVulkanType(prop.queueFlags);

            vk::Bool32 presentSupported{false};
            vk::Result res = PhysDevice.getSurfaceSupportKHR(i, Surface, &presentSupported);
            if (res == vk::Result::eSuccess)
            {
                if (presentSupported)
                {
                    presentFound = true;
                    roleFamilies[u32(QueueRole::Present)] = i;
                    roleFlags[u32(QueueRole::Present)] = FromVulkanType(prop.queueFlags);
                    roleFlags[u32(QueueRole::Graphics)] |= QueueRoleFlagBits::Present;
                }
            }
            else
            {
                CRVM_LOG(VulkanLogger, kWarning, "Failed to query presentation support for queue family {}", i);
            }
        }
        else if (!computeFound && prop.queueFlags & vk::QueueFlagBits::eCompute && !(prop.queueFlags & vk::QueueFlagBits::eGraphics))
        {
            computeFound = true;
            roleFamilies[u32(QueueRole::Compute)] = i;
            roleFlags[u32(QueueRole::Compute)] = FromVulkanType(prop.queueFlags);
        }
        else if (!transferFound && prop.queueFlags & vk::QueueFlagBits::eTransfer && !(prop.queueFlags & vk::QueueFlagBits::eGraphics))
        {
            transferFound = true;
            roleFamilies[u32(QueueRole::Transfer)] = i;
            roleFlags[u32(QueueRole::Transfer)] = FromVulkanType(prop.queueFlags);
        }
        if (!presentFound)
        {
            vk::Bool32 presentSupported{false};
            vk::Result res = PhysDevice.getSurfaceSupportKHR(i, Surface, &presentSupported);
            CRVM_LOG_IF(res != vk::Result::eSuccess, VulkanLogger, kWarning, "Failed to query presentation support for queue family {}", i);
            if (presentSupported)
            {
                presentFound = true;
                roleFamilies[u32(QueueRole::Present)] = i;
                roleFlags[u32(QueueRole::Present)] = FromVulkanType(prop.queueFlags) | QueueRoleFlagBits::Present;
            }
        }
        ++i;
        if (graphicsFound && transferFound && computeFound) break;
    }

    if (!graphicsFound || !transferFound || !computeFound || !presentFound)
    {
        return ResultError(RenderResult::NotSupported);
    }

    struct QueueSlot {
        u32 Family;
        u32 Index;
    };
    eastl::array<QueueSlot, kRoleCount> slots{};
    eastl::vector<u32> queuesPerFamily{};
    queuesPerFamily.resize(nQueueFamilies);
    queuesPerFamily.assign(nQueueFamilies, 0);

    QueueManager manager{};

    auto assign = [&](QueueRole Role) {
        const u32 family = roleFamilies[u32(Role)];
        VulkanQueue** roleAssignment = &manager.Roles[u32(Role)];
        if (queuesPerFamily[family] < props[family].queueCount)
        {
            u32 index = queuesPerFamily[family]++;
            slots[u32(Role)] = {family, index};
            auto& vq = manager.Queues.emplace_back(eastl::make_unique<VulkanQueue>());
            vq->RoleFlags = roleFlags[u32(Role)];
            vq->Family = family;
            vq->Index = index;
            *roleAssignment = vq.get();
        }
        else
        {
            slots[u32(Role)] = {family, 0};
            auto it = eastl::find_if(manager.Queues.begin(),
                                     manager.Queues.end(),
                                     [&](eastl::unique_ptr<VulkanQueue>& q) { return q->Family == family; });
            *roleAssignment = it->get();
        }
        manager.Roles[u32(Role)] = *roleAssignment;
    };

    assign(QueueRole::Graphics);
    if (roleFamilies[u32(QueueRole::Present)] == roleFamilies[u32(QueueRole::Graphics)])
    {
        slots[u32(QueueRole::Present)] = slots[u32(QueueRole::Graphics)];
        manager.Roles[u32(QueueRole::Present)] = manager.Roles[u32(QueueRole::Graphics)];
    }
    else
    {
        assign(QueueRole::Present);
    }

    assign(QueueRole::Transfer);
    assign(QueueRole::Compute);

    static constexpr eastl::array<f32, 4> kPriorities = {1.f, 1.f, 1.f, 1.f};
    for (u32 family = 0; family < nQueueFamilies; ++family)
    {
        if (queuesPerFamily[family] == 0) continue;
        vk::DeviceQueueCreateInfo info;
        info.queueFamilyIndex = family;
        info.queueCount = queuesPerFamily[family];
        info.pQueuePriorities = kPriorities.data();
        OutQueueCreateInfos.push_back(eastl::move(info));
    }

    return manager;
}
}
