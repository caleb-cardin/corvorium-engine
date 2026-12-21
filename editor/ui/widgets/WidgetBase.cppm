// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "EASTL/atomic.h"
#include "EASTL/string.h"

#include "imgui.h"
export module UI:WidgetBase;
import :Types;
import :WidgetInterfaces;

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
    const char* GetIDString() const {return StringId.c_str();};

    RegionLocation GetLastDockedRegion() const {return LastDockedRegion;}
    void SetLastDockedRegion(const RegionLocation Loc) {LastDockedRegion = Loc;};

protected:
    WidgetID Id{kInvalidId};
    eastl::string StringId{};
    RegionLocation LastDockedRegion{};
    ImGuiWindowFlags OpenFlags{ImGuiWindowFlags_None};
    bool Open{true};

    virtual void PreBuild() {}
    virtual void BuildContent() = 0;
    virtual void PostBuild() {}

private:
    inline static eastl::atomic<WidgetID> NextID{0};
};

template<typename T>
concept WidgetType = eastl::is_base_of_v<WidgetBase, T>;

void WidgetBase::Build()
{
    PreBuild();
    if (ImGui::Begin(GetIDString(), &Open, OpenFlags))
    {
        BuildContent();
    }
    ImGui::End();
    PostBuild();
}
}
