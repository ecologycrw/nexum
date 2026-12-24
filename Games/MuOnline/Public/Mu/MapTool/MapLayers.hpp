#pragma once

// How the map tool shows the attributes of a cell (the plan of slice 8, "A ferramenta do mapa"), only in the
// development build and with nothing of ImGui: the layers of color, one for each attribute that has a color,
// the color of a cell and the names of its attributes in Portuguese, the language of the panels. What each
// bit means is in Mu/World/MapAttributes.hpp.

#include <array>
#include <cstdint>

#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

// An attribute of a cell with its name and, on the map, its color.
struct AttributeLayer {
    // The bit of the attribute (Mu/World/MapAttributes.hpp).
    std::uint8_t bit = 0;
    const char* name = "";
    nexum::core::Rgba8 color;
};

// The colors of the map, all of them here. They are a choice of the Nexum, because the original has no such
// tool, and they are provisional until the owner approves the scene of proof of slice 8 (T24).
//
// The layers, in the order of the plan: a cell with more than one attribute has the color of the first one
// whose layer is on.
inline constexpr std::array<AttributeLayer, 6> kAttributeLayers{{
    {.bit = world::kNoGround, .name = "sem chão", .color = {.r = 58, .g = 38, .b = 92, .a = 255}},
    {.bit = world::kNoPassage, .name = "sem passagem", .color = {.r = 158, .g = 58, .b = 48, .a = 255}},
    {.bit = world::kWater, .name = "água", .color = {.r = 46, .g = 122, .b = 214, .a = 255}},
    {.bit = world::kSpecialHeight,
     .name = "altura especial",
     .color = {.r = 240, .g = 150, .b = 40, .a = 255}},
    {.bit = world::kAction, .name = "ação", .color = {.r = 226, .g = 84, .b = 186, .a = 255}},
    {.bit = world::kSafeZone, .name = "zona segura", .color = {.r = 82, .g = 176, .b = 92, .a = 255}},
}};
// The color of a cell with no attribute, or with none whose layer is on.
inline constexpr nexum::core::Rgba8 kGroundColor{.r = 206, .g = 199, .b = 180, .a = 255};
// The lines between the cells, which let the colors under them show.
inline constexpr nexum::core::Rgba8 kGridLineColor{.r = 0, .g = 0, .b = 0, .a = 60};

// The layers that are on, each one on at first.
struct LayersOn {
    // The bits of the attributes whose layers are on.
    std::uint8_t attributes = 0xFF;

    friend constexpr bool operator==(LayersOn, LayersOn) noexcept = default;
};

// The color of a cell with this value: that of its first attribute whose layer is on, in the order of
// kAttributeLayers, or that of the ground.
[[nodiscard]] nexum::core::Rgba8 ColorOfCell(std::uint8_t value, LayersOn layers) noexcept;

// Adds to `line` the names of every attribute of a cell with this value, whatever the layers that are on:
// those with a layer in the order of kAttributeLayers, so the first name is the one of the color with every
// layer on, and then the two without one, the mark of a character and the high camera. A value without
// attributes is the common ground, "chão". It asks for no memory (INV-13).
void AppendAttributeNames(nexum::debug::LogLine& line, std::uint8_t value) noexcept;

} // namespace mu::maptool
