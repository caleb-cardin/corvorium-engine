// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "common/Assert.hpp"

#include "EASTL/unique_ptr.h"
#include "EASTL/algorithm.h"

#include "imgui.h"
#include "imgui_internal.h"
module UI:WindowUIImpl;
import :WindowUI;
import :ViewportWidget;

namespace Corvorium::UI {
static constexpr auto* kLeftRegionName = "Region.Left";
static constexpr auto* kRightRegionName = "Region.Right";
static constexpr auto* kBottomRegionName = "Region.Bottom";
static constexpr auto* kCenterRegionName = "Region.Center";

static constexpr auto* kLeftRegionInnerName = "Region.Left.Inner";
static constexpr auto* kRightRegionInnerName = "Region.Right.Inner";
static constexpr auto* kBottomRegionInnerName = "Region.Bottom.Inner";
static constexpr auto* kCenterRegionInnerName = "Region.Center.Inner";

void WindowUI::Build()
{
    CRVM_ASSERT(pContext);
    ImGui::SetCurrentContext(pContext);
    ImGui::NewFrame();

    if (LayoutNeedsBuild()) BuildLayout();

    BuildMainMenuBar();
    BuildRegions();

    const bool windowSnapbackQueued = pContext->DockContext.Requests.size() > 0;

    for (auto it = Widgets.begin(); it < Widgets.end(); it++)
    {
        const auto& widget = *it;

        if (!widget->IsOpen())
        {
            it = Widgets.erase(it);
            continue;
        }

        const auto* window = ImGui::FindWindowByID(ImHashStr(widget->GetIDString()));
        if (!windowSnapbackQueued && window && window->WasActive && window->DockNode == nullptr && !ImGui::IsMouseDown(0))
            ImGui::SetNextWindowDockID(GetRegion(widget->GetLastDockedRegion()).InnerId, ImGuiCond_Always);
        else if (window && window->DockNode)
        {
            for (u8 i = 0; const auto& region: DockRegions)
            {
                if (region.InnerId == window->DockNode->ID)
                {
                    widget->SetLastDockedRegion(static_cast<RegionLocation>(i));
                }
                ++i;
            }
        }
        else
            ImGui::SetNextWindowDockID(GetRegion(widget->GetLastDockedRegion()).InnerId, ImGuiCond_FirstUseEver);

        widget->Build();
    }


    if (ShowDemo)
    {
        ImGui::ShowDemoWindow();
    }
}

WindowUI::WindowUI(const Windowing::WindowId Window, ImGuiContext* Context)
    : pContext{Context}
    , WindowId{Window}
{
    ImGui::SetCurrentContext(pContext);
    ImGuiIO& io = ImGui::GetIO();

    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 4.f;

    MainFrame = ImHashStr("EditorDockspace");
    GetRegion(RegionLocation::Left).InnerId = ImHashStr(kLeftRegionInnerName);
    GetRegion(RegionLocation::Right).InnerId = ImHashStr(kRightRegionInnerName);
    GetRegion(RegionLocation::Bottom).InnerId = ImHashStr(kBottomRegionInnerName);
    GetRegion(RegionLocation::Center).InnerId = ImHashStr(kCenterRegionInnerName);

    Widgets.emplace_back(eastl::make_unique<TestWidget>());
}

bool WindowUI::LayoutNeedsBuild() const { return !ImGui::DockBuilderGetNode(MainFrame); }

void WindowUI::BuildLayout()
{
    const ImGuiViewport* vp = ImGui::GetMainViewport();

    ImGui::DockBuilderAddNode(MainFrame, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(MainFrame, vp->WorkSize);

    ImGuiID leftover{};
    ImGui::DockBuilderSplitNode(MainFrame, ImGuiDir_Left, 0.2, &GetRegion(RegionLocation::Left).FrameId, &leftover);
    ImGui::DockBuilderSplitNode(leftover, ImGuiDir_Right, 0.25, &GetRegion(RegionLocation::Right).FrameId, &leftover);
    ImGui::DockBuilderSplitNode(leftover,
                                ImGuiDir_Down,
                                0.2,
                                &GetRegion(RegionLocation::Bottom).FrameId,
                                &GetRegion(RegionLocation::Center).FrameId);

    ImGui::DockBuilderDockWindow(kLeftRegionName, GetRegion(RegionLocation::Left).FrameId);
    ImGui::DockBuilderDockWindow(kRightRegionName, GetRegion(RegionLocation::Right).FrameId);
    ImGui::DockBuilderDockWindow(kBottomRegionName, GetRegion(RegionLocation::Bottom).FrameId);
    ImGui::DockBuilderDockWindow(kCenterRegionName, GetRegion(RegionLocation::Center).FrameId);

    ImGui::DockBuilderFinish(MainFrame);

    if (auto* root = ImGui::DockBuilderGetNode(MainFrame))
        root->SetLocalFlags(root->LocalFlags | ImGuiDockNodeFlags_NoDockingSplit);

    for (u32 i = 0; i < static_cast<u32>(RegionLocation::COUNT); ++i)
    {
        auto* frameNode = ImGui::DockBuilderGetNode(DockRegions[i].FrameId);
        CRVM_ASSERT(frameNode);
        frameNode->SetLocalFlags(frameNode->LocalFlags
                                 | ImGuiDockNodeFlags_NoDockingSplit
                                 | ImGuiDockNodeFlags_NoUndocking
                                 | ImGuiDockNodeFlags_NoDockingOverMe
                                 | ImGuiDockNodeFlags_NoTabBar
        );
    }
}

void WindowUI::BuildMainMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            ImGui::MenuItem("Show Demo", "", &ShowDemo);
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View"))
        {
            if (ImGui::BeginMenu("Left"))
            {
                if (ImGui::BeginMenu("Add Widget"))
                {
                    if (ImGui::MenuItem("Test Widget"))
                        Widgets.emplace_back(eastl::make_unique<TestWidget>(RegionLocation::Left));
                    ImGui::EndMenu();
                }
                ImGui::MenuItem("Split");
                ImGui::MenuItem("Merge");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Right"))
            {
                if (ImGui::BeginMenu("Add Widget"))
                {
                    if (ImGui::MenuItem("Test Widget"))
                        Widgets.emplace_back(eastl::make_unique<TestWidget>(RegionLocation::Right));
                    ImGui::EndMenu();
                }
                ImGui::MenuItem("Split");
                ImGui::MenuItem("Merge");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Bottom"))
            {
                if (ImGui::BeginMenu("Add Widget"))
                {
                    if (ImGui::MenuItem("Test Widget"))
                        Widgets.emplace_back(eastl::make_unique<TestWidget>(RegionLocation::Bottom));
                    ImGui::EndMenu();
                }
                ImGui::MenuItem("Split");
                ImGui::MenuItem("Merge");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Center"))
            {
                if (ImGui::BeginMenu("Add Widget"))
                {
                    if (ImGui::MenuItem("Test Widget"))
                        Widgets.emplace_back(eastl::make_unique<TestWidget>(RegionLocation::Center));
                    ImGui::EndMenu();
                }
                ImGui::MenuItem("Split");
                ImGui::MenuItem("Merge");
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

void WindowUI::BuildRegions()
{
    // FIXME: MAYBE/LEFTOVER These are just to show the regions for now. Soon, update this to be:
    //      ImGui::SetNextWindowDockID(RegionId); Panel->Draw(); for each panel docked here.

    auto buildRegion = [&](const char* Name, const RegionLocation Region) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{});
        const bool open = ImGui::Begin(Name, nullptr, ImGuiWindowFlags_NoTitleBar);
        ImGui::PopStyleVar(1);
        if (open)
        {
            ImGui::DockSpace(GetRegion(Region).InnerId, {}, ImGuiDockNodeFlags_NoDockingSplit);
        }
        ImGui::End();
    };

    ImGui::DockSpaceOverViewport(MainFrame, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    buildRegion(kLeftRegionName, RegionLocation::Left);
    buildRegion(kRightRegionName, RegionLocation::Right);
    buildRegion(kBottomRegionName, RegionLocation::Bottom);
    buildRegion(kCenterRegionName, RegionLocation::Center);
}
}
