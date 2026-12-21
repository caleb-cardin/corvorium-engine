// Copyright © 2026 Caleb Cardin. All rights reserved.
module;

export module UI:Types;
export import TypeDefs;
import Rendering;
import Windowing;
namespace Corvorium::UI {
export enum class RegionLocation : u8 {
    Left,
    Right,
    Bottom,
    Center,

    COUNT
};

export using WidgetID = u32;

}

