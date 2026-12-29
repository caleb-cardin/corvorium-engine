// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

#include "common/Assert.hpp"
#include "common/Logging.hpp"
#include "shaders/Bindless.hpp"

#include "EASTL/array.h"
#include "EASTL/fixed_hash_map.h"
#include "EASTL/numeric.h"

module Rendering:VulkanBindlessManagerImpl;
import :VulkanBindlessManager;
import :VulkanCore;
import :VulkanUtils;

import vulkan;

namespace Corvorium::Rendering::Vulkan {
static vk::DescriptorType ToVulkanDescriptor(Shader::BindlessResourceType Type)
{
    switch (Type)
    {
    case Shader::BindlessResourceType::Texture2D:
        return vk::DescriptorType::eSampledImage;
    case Shader::BindlessResourceType::StorageTexture2D:
        return vk::DescriptorType::eStorageImage;
    case Shader::BindlessResourceType::Texture3D:
        return vk::DescriptorType::eSampledImage;
    case Shader::BindlessResourceType::TextureCube:
        return vk::DescriptorType::eSampledImage;
    case Shader::BindlessResourceType::Sampler:
        return vk::DescriptorType::eSampler;
    case Shader::BindlessResourceType::SamplerComp:
        return vk::DescriptorType::eSampler;
    default: break;
    }
    CRVM_ASSERT(!"Unhandled Shader::BindlessResourceType");
    return vk::DescriptorType{};
}

inline static u32 GetResourceBudget(const VulkanConfig::BindlessLimits& Limits, vk::DescriptorType Type)
{
    switch (Type)
    {
    case vk::DescriptorType::eSampledImage: return Limits.SampledImageCount;
    case vk::DescriptorType::eStorageImage: return Limits.StorageImageCount;
    case vk::DescriptorType::eSampler: return Limits.SamplerCount;
    default: CRVM_LOG(VulkanLogger, kError, "Unknown resource."); return 0;
    }
}

using BindlessCounts = eastl::array<u32, Shader::kBindlessArraySize>;

inline static BindlessCounts ComputeBindlessResourceCounts(const VulkanConfig::BindlessLimits& Limits)
{
    eastl::fixed_hash_map<vk::DescriptorType, u32, 3, 5, false> totalWeights{
        {vk::DescriptorType::eSampledImage, 0},
        {vk::DescriptorType::eStorageImage, 0},
        {vk::DescriptorType::eSampler, 0}
    };

    eastl::for_each(Shader::kBindlessArray.begin(),
                    Shader::kBindlessArray.end(),
                    [&totalWeights](const Shader::BindlessDesc& Desc) {
                        totalWeights[ToVulkanDescriptor(Desc.Type)] += Desc.Weight;
                    });

    BindlessCounts counts{};
    for (u32 i = 0; const auto& desc: Shader::kBindlessArray)
    {
        const vk::DescriptorType Type = ToVulkanDescriptor(desc.Type);
        counts[i++] = (GetResourceBudget(Limits, Type) * desc.Weight) / totalWeights.at(Type);
    }
    return counts;
}

Result<VulkanBindlessManager> VulkanBindlessManager::Create(VulkanCore* Core)
{
    CRVM_ASSERT(Core);

    const BindlessCounts bindlessCounts = ComputeBindlessResourceCounts(Core->GetConfig().Bindless);
    vk::Device device = Core->GetDevice();
    vk::DescriptorSetLayout dsLayout; {
        eastl::array<vk::DescriptorSetLayoutBinding, Shader::kBindlessArraySize> bindings{};
        eastl::array<vk::DescriptorBindingFlags, Shader::kBindlessArraySize> flags{};

        for (u32 i = 0; i < Shader::kBindlessArraySize; ++i)
        {
            vk::DescriptorSetLayoutBinding& b = bindings[i];
            b.binding = Shader::kBindlessArray[i].Binding;
            b.descriptorType = ToVulkanDescriptor(Shader::kBindlessArray[i].Type);
            b.descriptorCount = bindlessCounts[i];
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

        auto res = device.createDescriptorSetLayout(info);
        CRVM_LOG_RETURN_IF(!res.has_value(),
                           Fail(Error::InitializationFailed),
                           VulkanLogger,
                           kError,
                           "Failed to create bindless descriptor layout.");
        dsLayout = res.value;
    }

    vk::PushConstantRange pcr;
    pcr.stageFlags = vk::ShaderStageFlagBits::eAll;
    pcr.offset = 0;
    pcr.size = sizeof(Shader::PushData);

    vk::PipelineLayout pLayout; {
        vk::PipelineLayoutCreateInfo info{};
        info.setLayoutCount = 1;
        info.pSetLayouts = &dsLayout;
        info.pushConstantRangeCount = 1;
        info.pPushConstantRanges = &pcr;

        auto res = device.createPipelineLayout(info);
        CRVM_LOG_RETURN_IF(!res.has_value(),
                           [&]() {device.destroyDescriptorSetLayout(dsLayout); return Fail(Error::InitializationFailed);}(),
                           VulkanLogger,
                           kError,
                           "Failed to create bindless descriptor layout.");
        pLayout = res.value;
    }

    vk::DescriptorPool pool; {
        const VulkanConfig::BindlessLimits& limits = Core->GetConfig().Bindless;
        eastl::array<vk::DescriptorPoolSize, 3> sizes{};
        sizes[0].type = vk::DescriptorType::eSampledImage;
        sizes[0].descriptorCount = limits.SampledImageCount;

        sizes[1].type = vk::DescriptorType::eStorageImage;
        sizes[1].descriptorCount = limits.StorageImageCount;

        sizes[2].type = vk::DescriptorType::eSampler;
        sizes[2].descriptorCount = limits.SamplerCount;

        vk::DescriptorPoolCreateInfo info;
        info.flags = vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind;
        info.poolSizeCount = static_cast<u32>(sizes.size());
        info.pPoolSizes = sizes.data();
        info.maxSets = 1;

        auto res = device.createDescriptorPool(info);
        CRVM_LOG_RETURN_IF(!res.has_value(),
                           [&]() {
                           device.destroyPipelineLayout(pLayout);
                           device.destroyDescriptorSetLayout(dsLayout);
                           return Fail(Error::InitializationFailed);
                           }(),
                           VulkanLogger,
                           kError,
                           "Failed to create bindless descriptor pool.");
        pool = res.value;
    }

    vk::DescriptorSet ds; {
        vk::DescriptorSetAllocateInfo info;
        info.descriptorPool = pool;
        info.descriptorSetCount = 1;
        info.pSetLayouts = &dsLayout;

        auto res = device.allocateDescriptorSets(&info, &ds);
        CRVM_LOG_RETURN_IF(res != vk::Result::eSuccess,
                           [&]() {
                           device.destroyDescriptorPool(pool);
                           device.destroyPipelineLayout(pLayout);
                           device.destroyDescriptorSetLayout(dsLayout);
                           return Fail(Error::InitializationFailed);
                           }(),
                           VulkanLogger,
                           kError,
                           "Failed to create bindless descriptor set.");
    }

    VulkanBindlessManager manager{};
    manager.Core = Core;
    manager.DescriptorSetLayout = dsLayout;
    manager.PushConstantRange = pcr;
    manager.PipelineLayout = pLayout;

    manager.Pool = pool;
    manager.DescriptorSet = ds;

    for (const auto& desc: Shader::kBindlessArray)
    {
        manager.BindlessSlotAlloc.emplace_back(SlotAllocator(bindlessCounts[static_cast<u32>(desc.Type)]));
    }

    if (const Status status = manager.CreateSamplerDescriptors(); !status)
        return Fail(status.error());

    return manager;
}

VulkanBindlessManager::~VulkanBindlessManager()
{
    if (Core)
    {
        vk::Device device = Core->GetDevice();
        DescriptorSet = nullptr;
        if (Pool) device.destroyDescriptorPool(Pool);
        Pool = nullptr;
        if (PipelineLayout) device.destroyPipelineLayout(PipelineLayout);
        PipelineLayout = nullptr;
        if (DescriptorSetLayout) device.destroyDescriptorSetLayout(DescriptorSetLayout);
        DescriptorSetLayout = nullptr;

        Images.clear();

        for (const auto& kv : Samplers)
        {
            vk::Sampler sampler = kv.second.Sampler;
            device.destroySampler(sampler);
        }
    }
}

Result<ImageHandle> VulkanBindlessManager::CreateImage(const ImageCreateParams& Params)
{
    auto imgResult = VulkanImage::Create(Params);
    if (!imgResult) return Fail(imgResult.error());

    auto handle = ImageHandle::New();

    VulkanTransferScheduler* transferScheduler = Core->GetTransferScheduler();

    ImageEntry imageEntry{eastl::move(imgResult.value())};
    if (Params.Usage & vk::ImageUsageFlagBits::eSampled)
    {
        // TODO : Cube Textures
        imageEntry.SampledType = Params.Extent.depth == 1
                                                ? Shader::BindlessResourceType::Texture2D
                                                : Shader::BindlessResourceType::Texture3D;
        // TODO : vk::ImageLayout - hard-coded expected layout may be insufficient if images are used as render targets
        imageEntry.Sampled = {RegisterTexture(imageEntry.SampledType, imageEntry.Image.GetImageView(), vk::ImageLayout::eShaderReadOnlyOptimal)};
    }
    if (Params.Usage & vk::ImageUsageFlagBits::eStorage)
    {
        imageEntry.Storage = {
            RegisterTexture(Shader::BindlessResourceType::StorageTexture2D, imageEntry.Image.GetImageView(), vk::ImageLayout::eGeneral)
        };
    }

    auto [it, success] = Images.try_emplace(handle, eastl::move(imageEntry));
    CRVM_ASSERT(success);

    transferScheduler->InitImage(handle);

    return handle;
}

void VulkanBindlessManager::DestroyImage(ImageHandle Image, const u32 CurrentFrame)
{
    CRVM_LOG_RETURN_IF(!Images.contains(Image), /*void*/;, VulkanLogger, kError, "Attempting to destroy non-existant Image.");
    ImagesToDestroy[CurrentFrame].emplace_back(Image);
}

VulkanImage* VulkanBindlessManager::GetImage(const ImageHandle Image)
{
    if (Images.contains(Image))
    {
        return &Images.at(Image).Image;
    }
    return nullptr;
}

const VulkanImage* VulkanBindlessManager::GetImage(const ImageHandle Image) const
{
    if (Images.contains(Image))
    {
        return &Images.at(Image).Image;
    }
    return nullptr;
}

bool VulkanBindlessManager::Contains(const ImageHandle Image) const
{
    return Images.contains(Image);
}

u32 VulkanBindlessManager::GetBindlessImageIndex(const ImageHandle Image, const BindlessAccess Access)
{
    if (Images.contains(Image))
    {
        const auto& entry = Images.at(Image);
        switch (Access) {
        case BindlessAccess::Sampled:
            return entry.Sampled.Slot;
        case BindlessAccess::Storage:
            return entry.Storage.Slot;
        default:
            break;
        }
    }
    return kInvalidIndex;
}

u32 VulkanBindlessManager::GetBindlessSamplerIndex(SamplerPreset Sampler)
{
    if (Samplers.contains(Sampler))
    {
        const auto& entry = Samplers.at(Sampler);
        return entry.Slot.Slot;
    }
    return kInvalidIndex;
}

void VulkanBindlessManager::NotifyFrameCompleted(const u32 FrameIndex)
{
    FlushPendingDestruction(FrameIndex);

    for (auto& slotAlloc : BindlessSlotAlloc)
    {
        slotAlloc.NotifyFrameCompleted();
    }
}

void VulkanBindlessManager::UpdateAndFlushDescriptors()
{
    if (PendingDescriptorWrites.empty()) return;

    PendingImageInfos.reserve(PendingDescriptorWrites.size());
    PendingWrites.reserve(PendingDescriptorWrites.size());

    for (const auto& pendingWrite: PendingDescriptorWrites)
    {
        const auto& desc = Shader::kBindlessArray[static_cast<u32>(pendingWrite.Type)];
        PendingImageInfos.push_back(vk::DescriptorImageInfo{pendingWrite.Sampler, pendingWrite.View, pendingWrite.Layout});

        vk::WriteDescriptorSet& write = PendingWrites.emplace_back();
        write.dstSet = DescriptorSet;
        write.dstBinding = desc.Binding;
        write.dstArrayElement = pendingWrite.Slot;
        write.descriptorCount = 1;
        write.descriptorType = ToVulkanDescriptor(desc.Type);
        write.pImageInfo = &PendingImageInfos.back();
    }
    vk::Device device = Core->GetDevice();
    device.updateDescriptorSets(static_cast<u32>(PendingWrites.size()), PendingWrites.data(), 0, nullptr);
    PendingImageInfos.clear();
    PendingWrites.clear();
    PendingDescriptorWrites.clear();
}

Status VulkanBindlessManager::CreateSamplerDescriptors()
{
    const bool anisotropyEnabled = Core->GetConfig().DeviceFeatures.IsEnabled(Features::Features::SamplerAnisotropy);
    float maxAnisotropy = 16.0f; {
        vk::PhysicalDevice physicalDevice = Core->GetPhysicalDevice();
        vk::PhysicalDeviceProperties props;
        physicalDevice.getProperties(&props);
        maxAnisotropy = eastl::min(maxAnisotropy, props.limits.maxSamplerAnisotropy);
    }

    vk::Device device = Core->GetDevice();
    vk::SamplerCreateInfo info;
    info.anisotropyEnable = anisotropyEnabled;
    info.minLod = 0;
    info.maxLod = vk::LodClampNone;

    auto makeSampler = [&](const SamplerPreset Preset, Shader::BindlessResourceType ResType) -> Status {
        const auto res = device.createSampler(info);
        CRVM_LOG_RETURN_IF(!res.has_value(), Fail(Error::InitializationFailed), VulkanLogger, kError, "Failed to create sampler preset");
        const u32 slot = BindlessSlotAlloc[static_cast<u32>(ResType)].Acquire();
        CRVM_ASSERT(slot != kInvalidIndex);
        auto [it, success] = Samplers.try_emplace(Preset, SamplerEntry{res.value, slot});
        CRVM_LOG_RETURN_IF(!success, Fail(Error::InitializationFailed), VulkanLogger, kError, "Failed to create sampler preset");

        PendingDescriptorWrite& write = PendingDescriptorWrites.emplace_back();
        write.Type = ResType;
        write.Slot = slot;
        write.Sampler = it->second.Sampler;

        return {};
    };


    // SamplerPreset::LinearClamp
    info.magFilter = info.minFilter = vk::Filter::eLinear;
    info.addressModeU = info.addressModeV = info.addressModeW = vk::SamplerAddressMode::eClampToEdge;
    info.mipmapMode = vk::SamplerMipmapMode::eLinear;
    info.maxAnisotropy = 1.0f;
    auto err = makeSampler(SamplerPreset::LinearClamp, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    // SamplerPreset::LinearWrap
    info.addressModeU = info.addressModeV = info.addressModeW = vk::SamplerAddressMode::eRepeat;
    err = makeSampler(SamplerPreset::LinearWrap, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    // SamplerPreset::NearestWrap
    info.magFilter = info.minFilter = vk::Filter::eNearest;
    info.mipmapMode = vk::SamplerMipmapMode::eNearest;
    err = makeSampler(SamplerPreset::NearestWrap, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    // SamplerPreset::NearestClamp
    info.addressModeU = info.addressModeV = info.addressModeW = vk::SamplerAddressMode::eClampToEdge;
    err = makeSampler(SamplerPreset::NearestClamp, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    // SamplerPreset::Anisotropic
    info.magFilter = info.minFilter = vk::Filter::eLinear;
    info.addressModeU = info.addressModeV = info.addressModeW = vk::SamplerAddressMode::eRepeat;
    info.mipmapMode = vk::SamplerMipmapMode::eLinear;
    info.maxAnisotropy = maxAnisotropy;
    err = makeSampler(SamplerPreset::Anisotropic, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    // SamplerPreset::ShadowCompare
    info.magFilter = info.minFilter = vk::Filter::eLinear;
    info.addressModeU = info.addressModeV = info.addressModeW = vk::SamplerAddressMode::eClampToEdge;
    info.mipmapMode = vk::SamplerMipmapMode::eNearest;
    info.maxAnisotropy = 1.0f;
    info.compareEnable = true;
    info.compareOp = vk::CompareOp::eLessOrEqual;
    err = makeSampler(SamplerPreset::ShadowCompare, Shader::BindlessResourceType::Sampler);
    if (!err) return err;

    return {};
}

void VulkanBindlessManager::FlushPendingDestruction(const u32 FrameIndex)
{
    for (const auto& handle : ImagesToDestroy[FrameIndex])
    {
        if (!Images.contains(handle)) continue;

        const auto it = Images.find(handle);

        ImageEntry& entry = it->second;

        if (entry.Sampled.Slot != kInvalidIndex)
        {
            auto& slots = BindlessSlotAlloc[static_cast<u32>(entry.SampledType)];
            slots.Release(entry.Sampled.Slot);
        }
        if (entry.Storage.Slot != kInvalidIndex)
        {
            BindlessSlotAlloc[static_cast<u32>(Shader::BindlessResourceType::StorageTexture2D)].Release(entry.Storage.Slot);
        }

        Images.erase(it);
    }
    ImagesToDestroy[FrameIndex].clear();
}

VulkanBindlessManager::BindlessSlot VulkanBindlessManager::RegisterTexture(
    Shader::BindlessResourceType Type,
    vk::ImageView View,
    vk::ImageLayout Layout)
{
    SlotAllocator& alloc = BindlessSlotAlloc[static_cast<u32>(Type)];
    BindlessSlot slot = {alloc.Acquire()};

    PendingDescriptorWrite& write = PendingDescriptorWrites.emplace_back();
    write.Type = Type;
    write.Slot = slot.Slot;
    write.View = View;
    write.Layout = Layout;

    return slot;
}

VulkanBindlessManager::SlotAllocator::SlotAllocator(const u32 Size)
{
    CRVM_ASSERT(Size > 0);
    Slots.resize(Size);
    for (u32 i = 1; auto& slot: Slots)
    {
        slot.Next = i++;
    }
    Slots.back().Next = kInvalidIndex;
}

u32 VulkanBindlessManager::SlotAllocator::Acquire()
{
    CRVM_LOG_RETURN_IF(Head == kInvalidIndex, {}, VulkanLogger, kError, "Bindless array over-allocation.");
    const u32 slot = Head;
    ++Slots[Head].Gen;
    Head = Slots[Head].Next;
    return slot;
}

void VulkanBindlessManager::SlotAllocator::Release(u32 Slot)
{
    if (Slot < Slots.size())
    {
        ++Slots[Slot].Gen;
        FramePending.emplace_back(Slot);
    }
}

void VulkanBindlessManager::SlotAllocator::NotifyFrameCompleted()
{
    for (const u32 index : FramePending)
    {
        const u32 next = Head;
        Head = index;
        Slots[Head].Next = next;
    }
    FramePending.clear();
}
}
