// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"

#include "EASTL/vector.h"
#include "EASTL/array.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/unique_ptr.h"
export module Rendering:VulkanQueue;
import :Types;
import :VulkanUtils;
import TypeDefs;

import std;
import vulkan;

namespace Corvorium::Rendering::Vulkan {
enum class QueueSharing : u8 {
    Exclusive,
    Shared
};

vk::SharingMode ToVulkanType(QueueSharing Sharing)
{
    return Sharing == QueueSharing::Exclusive ? vk::SharingMode::eExclusive : vk::SharingMode::eConcurrent;
}

enum class QueueRole : u8 {
    Graphics,
    Compute,
    Transfer,
    Present,
    QUEUE_ROLE_COUNT
};

class VulkanQueue {
public:
    VulkanQueue() = default;
    ~VulkanQueue() = default;

    VulkanQueue(const VulkanQueue&) = delete;
    VulkanQueue& operator=(const VulkanQueue&) = delete;
    VulkanQueue(VulkanQueue&&) = default;
    VulkanQueue& operator=(VulkanQueue&&) = default;

    vk::Result Submit(vk::SubmitInfo2 Info, vk::Fence Signal)
    {
        std::scoped_lock<std::mutex> lk{Mutex};
        return Queue.submit2(Info, Signal);
    }

    vk::Result Present(vk::PresentInfoKHR Info)
    {
        std::scoped_lock<std::mutex> lk{Mutex};
        return Queue.presentKHR(Info);
    }

    u32 GetFamily() const {return Family;}

private:
    friend class QueueManager;
    vk::Queue Queue{};
    u32 Family;
    u32 Index;
    std::mutex Mutex{};
};

class QueueManager {
    static constexpr u32 kRoleCount = static_cast<u32>(QueueRole::QUEUE_ROLE_COUNT);

public:
    QueueManager() = default;
    ~QueueManager() = default;

    QueueManager(const QueueManager&) = delete;
    QueueManager& operator=(const QueueManager&) = delete;
    QueueManager(QueueManager&&) = default;
    QueueManager& operator=(QueueManager&&) = default;

    static ResultValue<QueueManager> Create(vk::PhysicalDevice PhysDevice,
                                            vk::SurfaceKHR Surface,
                                            eastl::vector<vk::DeviceQueueCreateInfo>& OutQueueCreateInfos);

    void BindQueues(vk::Device Device)
    {
        for (auto& vq : Queues)
        {
            vq->Queue = Device.getQueue(vq->Family, vq->Index);
        }
        Bound = true;
    }

    VulkanQueue* Get(QueueRole Role) const
    {
        CRVM_ASSERT(Bound);
        return Roles[u32(Role)];
    }

    u32 GetFamily(QueueRole Role) const
    {
        CRVM_ASSERT(Bound);
        return Roles[u32(Role)]->Family;
    }

    QueueSharing GetSharing(QueueRole Lhs, QueueRole Rhs) const
    {
        return Roles[u32(Lhs)]->Family == Roles[u32(Rhs)]->Family ? QueueSharing::Exclusive : QueueSharing::Shared;
    }

private:
    eastl::fixed_vector<eastl::unique_ptr<VulkanQueue>, kRoleCount> Queues{};
    eastl::array<VulkanQueue*, kRoleCount> Roles{};
    bool Bound{false};
};
}
