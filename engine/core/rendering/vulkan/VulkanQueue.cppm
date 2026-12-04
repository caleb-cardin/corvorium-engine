// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "common/FlagTypeMacro.hpp"

#include "EASTL/array.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/span.h"
#include "EASTL/unique_ptr.h"
#include "EASTL/vector.h"

module Rendering:VulkanQueue;
import :Types;
import :VulkanUtils;
import Flags;

import std;
import vulkan;

namespace Corvorium {
namespace Rendering::Vulkan {
enum class QueueRole : u8 {
    Graphics,
    Compute,
    Transfer,
    Present,
    COUNT
};

enum class QueueRoleFlagBits : u8 {
    Graphics FLAG_BIT(0),
    Compute FLAG_BIT(1),
    Transfer FLAG_BIT(2),
    Present FLAG_BIT(3)
};

DECLARE_FLAG_TYPE_PRIVATE(QueueRoleFlags, QueueRoleFlagBits, Rendering::Vulkan);

class VulkanQueue {
public:
    VulkanQueue() = default;
    ~VulkanQueue() = default;

    VulkanQueue(const VulkanQueue&) = delete;
    VulkanQueue& operator=(const VulkanQueue&) = delete;
    VulkanQueue(VulkanQueue&&) = default;
    VulkanQueue& operator=(VulkanQueue&&) = default;

    vk::Result Submit(eastl::span<vk::SubmitInfo2> Infos, vk::Fence Signal)
    {
        std::scoped_lock<std::mutex> lk{Mutex};
        if (Infos.size())
            return Queue.submit2(static_cast<u32>(Infos.size()), Infos.data(), Signal);
        else
            return Queue.submit2(0, nullptr, Signal);
    }

    vk::Result Present(vk::PresentInfoKHR Info)
    {
        CRVM_ASSERT_MSG(RoleFlags & QueueRoleFlagBits::Present, "Present() called on queue which does not support presentation!");
        std::scoped_lock<std::mutex> lk{Mutex};
        return Queue.presentKHR(Info);
    }

    QueueRoleFlags GetRoleFlags() const { return RoleFlags; }

    u32 GetFamily() const { return Family; }
    u32 GetIndex() const { return Index; }

private:
    friend class QueueManager;
    vk::Queue Queue{};
    QueueRoleFlags RoleFlags{};
    u32 Family;
    u32 Index;
    std::mutex Mutex{};
};

class QueueManager {
    static constexpr u32 kRoleCount = static_cast<u32>(QueueRole::COUNT);

public:
    QueueManager() = default;
    ~QueueManager() = default;

    QueueManager(const QueueManager&) = delete;
    QueueManager& operator=(const QueueManager&) = delete;
    QueueManager(QueueManager&&) = default;
    QueueManager& operator=(QueueManager&&) = default;

    static ResultValue<QueueManager> Create(vk::Instance Instance,
                                            vk::PhysicalDevice PhysDevice,
                                            eastl::vector<vk::DeviceQueueCreateInfo>& OutQueueCreateInfos);

    void BindQueues(vk::Device Device)
    {
        for (auto& vq: Queues)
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

    VulkanQueue* Get(QueueRoleFlags Flags) const
    {
        for (auto* queue: Roles)
        {
            if (!queue) continue;
            const QueueRoleFlags qf = queue->GetRoleFlags();
            if ((qf & Flags) == Flags) return queue;
        }
        return nullptr;
    }

    u32 GetFamily(QueueRole Role) const
    {
        CRVM_ASSERT(Bound);
        return Roles[u32(Role)]->Family;
    }

    ResultValue<u32> GetFirstFamily(QueueRoleFlags Role) const
    {
        CRVM_ASSERT(Bound);
        for (const auto& q: Queues)
        {
            if ((q->GetRoleFlags() & Role) == Role)
            {
                return q->GetFamily();
            }
        }
        return ResultError(RenderResult::InternalError);
    }

private:
    eastl::fixed_vector<eastl::unique_ptr<VulkanQueue>, kRoleCount> Queues{};
    eastl::array<VulkanQueue*, kRoleCount> Roles{};
    bool Bound{false};
};
}
}
