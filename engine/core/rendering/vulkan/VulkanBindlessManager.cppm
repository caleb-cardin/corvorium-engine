// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Logging.hpp"

#include "shaders/Bindless.hpp"

#include "EASTL/array.h"
#include "EASTL/fixed_map.h"
#include "EASTL/fixed_vector.h"
#include "EASTL/hash_map.h"
#include "EASTL/vector_map.h"
#include "EASTL/vector.h"
module Rendering:VulkanBindlessManager;
import :Types;
import :VulkanImage;
import :VulkanUtils;


import vulkan;

namespace Corvorium::Rendering::Vulkan {
class VulkanCore;
class VulkanBuffer;

enum class BindlessAccess : u8 {
    Sampled,
    Storage
};

class VulkanBindlessManager {
    static constexpr u32 kInvalidIndex = ~0ul;
public:
    static Result<VulkanBindlessManager> Create(VulkanCore* Core);

    ~VulkanBindlessManager();
    VulkanBindlessManager(const VulkanBindlessManager&) = delete;
    VulkanBindlessManager& operator=(const VulkanBindlessManager&) = delete;
    VulkanBindlessManager(VulkanBindlessManager&&) noexcept = default;
    VulkanBindlessManager& operator=(VulkanBindlessManager&&) noexcept = default;

    [[nodiscard]] vk::DescriptorSet GetDescriptorSet() const {return DescriptorSet;}
    [[nodiscard]] vk::DescriptorSetLayout GetDescriptorSetLayout() const {return DescriptorSetLayout;}
    [[nodiscard]] vk::PushConstantRange GetPushConstantRange() const {return PushConstantRange;}
    [[nodiscard]] vk::PipelineLayout GetPipelineLayout() const {return PipelineLayout;}

    [[nodiscard]] Result<ImageHandle> CreateImage(const ImageCreateParams& Params);
    void DestroyImage(ImageHandle Image, u32 CurrentFrame);

    [[nodiscard]] VulkanImage* GetImage(ImageHandle Image);
    [[nodiscard]] const VulkanImage* GetImage(ImageHandle Image) const;
    [[nodiscard]] bool Contains(ImageHandle Image) const;
    [[nodiscard]] u32 GetBindlessImageIndex(ImageHandle Image, BindlessAccess Access);
    [[nodiscard]] u32 GetBindlessSamplerIndex(SamplerPreset Sampler);

    void NotifyFrameCompleted(u32 FrameIndex);
    void UpdateAndFlushDescriptors();

private:
    class SlotAllocator {
    public:
        struct LinkedEntry {
            u32 Next{kInvalidIndex};
            u32 Gen{0};
        };

        struct Slot {
            u32 Index{kInvalidIndex};
            u32 Gen{0};
        };

        SlotAllocator(u32 Size);
        ~SlotAllocator() = default;

        [[nodiscard]] u32 Acquire();
        void Release(u32 Slot);
        void NotifyFrameCompleted();

    private:
        eastl::vector<LinkedEntry> Slots;
        eastl::vector<u32> FramePending;
        u32 Head{0};
    };

    struct PendingDescriptorWrite {
        Shader::BindlessResourceType Type;
        u32 Slot;
        vk::Sampler Sampler{nullptr};
        vk::ImageView View{nullptr};
        vk::ImageLayout Layout{};
    };

    struct BindlessSlot {
        u32 Slot{kInvalidIndex};
    };

    struct ImageEntry {
        VulkanImage Image{};
        Shader::BindlessResourceType SampledType{};
        BindlessSlot Sampled{};
        BindlessSlot Storage{};
    };

    struct SamplerEntry {
        vk::Sampler Sampler{};
        BindlessSlot Slot{};
    };

    Auto<VulkanCore*> Core;
    Auto<vk::DescriptorSetLayout> DescriptorSetLayout;
    vk::PushConstantRange PushConstantRange;
    Auto<vk::PipelineLayout> PipelineLayout;

    Auto<vk::DescriptorPool> Pool;
    Auto<vk::DescriptorSet> DescriptorSet;

    eastl::vector<vk::DescriptorImageInfo> PendingImageInfos;
    eastl::vector<vk::WriteDescriptorSet> PendingWrites;
    eastl::vector<PendingDescriptorWrite> PendingDescriptorWrites;

    eastl::fixed_vector<SlotAllocator, Shader::kBindlessArraySize, false> BindlessSlotAlloc;

    //eastl::hash_map<BufferHandle, VulkanBuffer, HandleHash> Buffers{}; TODO : Vulkan buffer
    eastl::hash_map<ImageHandle, ImageEntry, HandleHash> Images{};
    eastl::array<eastl::vector<ImageHandle>, kMaxFramesInFlight> ImagesToDestroy{};

    eastl::hash_map<SamplerPreset, SamplerEntry> Samplers{};

    Status CreateSamplerDescriptors();

    void FlushPendingDestruction(u32 FrameIndex);

    [[nodiscard]] BindlessSlot RegisterTexture(Shader::BindlessResourceType Type, vk::ImageView View, vk::ImageLayout Layout);

    VulkanBindlessManager() = default;
};

}
