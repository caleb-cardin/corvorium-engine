// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "EASTL/atomic.h"
#include "EASTL/span.h"
#include "EASTL/string.h"
#include "EASTL/type_traits.h"

#include "imgui.h"
#include "imgui_internal.h"
export module UI:WidgetBase;
import :Types;

import std;

namespace Corvorium::UI {

class WidgetBase {
protected:
    WidgetBase()
        : Id{NextID.add_fetch(1u)}
    {}

public:
    static constexpr u32 kInvalidId{~0u};

    virtual ~WidgetBase() = default;

    WidgetBase(const WidgetBase&) = default;
    WidgetBase& operator=(const WidgetBase&) = default;

    WidgetBase(WidgetBase&&) noexcept = default;
    WidgetBase& operator=(WidgetBase&&) noexcept = default;

    void Build();
    bool IsOpen() const {return Open;};

    virtual u32 GetID() const {return Id;};
    virtual const char* GetIDString() const = 0;

    RegionLocation GetLastDockedRegion() const {return LastDockedRegion;}
    void SetLastDockedRegion(const RegionLocation Loc) {LastDockedRegion = Loc;};

protected:
    u32 Id{kInvalidId};
    RegionLocation LastDockedRegion{};
    ImGuiWindowFlags OpenFlags{ImGuiWindowFlags_None};
    bool Open{true};

    virtual void BuildContent() = 0;

private:
    inline static eastl::atomic<u32> NextID{0};
};

void WidgetBase::Build()
{
    if (ImGui::Begin(GetIDString(), &Open, OpenFlags))
    {
        BuildContent();
    }
    ImGui::End();
}
}
