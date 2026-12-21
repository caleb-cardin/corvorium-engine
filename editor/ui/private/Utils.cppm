// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "EASTL/bit.h"

#include "imgui.h"
module UI:Utils;
import Rendering;
namespace Corvorium::UI::Util {
constexpr ImTextureID ImageToID(const Rendering::ImageHandle Handle)
{
    return eastl::bit_cast<ImTextureID>(Handle);
}

constexpr Rendering::ImageHandle IDToImage(const ImTextureID Id)
{
    const Rendering::ImageHandle handle = eastl::bit_cast<Rendering::ImageHandle>(Id);
    return handle;
}
}
