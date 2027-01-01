#pragma once

// How the map tool shows the attributes of a cell (the plan of slice 8, "A ferramenta do mapa"), only in the
// development build and with nothing of ImGui: the layers of color, one for each attribute that has a color,
// one for the ground and one for the cells where only the client walks; the color of a cell, the names of its
// attributes in Portuguese, the language of the panels, and how many cells of a map each layer has. What each
// bit means, and the rules of walking, are in Mu/World/MapAttributes.hpp.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

// How many values a cell may have.
inline constexpr std::size_t kCellValues = 256;

// An attribute of a cell with its name and, on the map, its color.
struct AttributeLayer {
    // The bit of the attribute (Mu/World/MapAttributes.hpp).
    std::uint8_t bit = 0;
    const char* name = "";
    nexum::core::Rgba8 color;
};

// The colors of the map, all of them here. They are a choice of the Nexum, because the original has no such
// tool, which the owner approves in the image of the proof scene (MapCapture.hpp), so a change here needs a
// new approval. No two of them are near for a common eye, nor for one that does not tell some colors apart.
//
// The layers, in the order of the plan: a cell with more than one attribute has the color of the first one
// whose layer is on.
inline constexpr std::array<AttributeLayer, 6> kAttributeLayers{{
    {.bit = world::kNoGround, .name = "sem chão", .color = {.r = 78, .g = 56, .b = 116, .a = 255}},
    {.bit = world::kNoPassage, .name = "sem passagem", .color = {.r = 158, .g = 58, .b = 48, .a = 255}},
    {.bit = world::kWater, .name = "água", .color = {.r = 33, .g = 126, .b = 239, .a = 255}},
    {.bit = world::kSpecialHeight,
     .name = "altura especial",
     .color = {.r = 240, .g = 150, .b = 40, .a = 255}},
    {.bit = world::kAction, .name = "ação", .color = {.r = 221, .g = 78, .b = 160, .a = 255}},
    {.bit = world::kSafeZone, .name = "zona segura", .color = {.r = 83, .g = 167, .b = 110, .a = 255}},
}};
// The ground: the color of a cell with no attribute, or with none whose layer is on.
inline constexpr const char* kGroundName = "chão";
inline constexpr nexum::core::Rgba8 kGroundColor{.r = 206, .g = 199, .b = 180, .a = 255};
// The cells where only the client walks (world::OnlyClientWalks), whose layer paints over all the others.
inline constexpr const char* kOnlyClientWalksName = "só o cliente anda";
inline constexpr nexum::core::Rgba8 kOnlyClientWalksColor{.r = 190, .g = 255, .b = 40, .a = 255};
// A cell that no layer paints: nothing is drawn there, and the background of the panel shows.
inline constexpr nexum::core::Rgba8 kNoColor{.r = 0, .g = 0, .b = 0, .a = 0};
// The lines between the cells, which let the colors under them show.
inline constexpr nexum::core::Rgba8 kGridLineColor{.r = 0, .g = 0, .b = 0, .a = 60};
// The two frames around the cell that is chosen, the light one next to it and the dark one around both, so
// they show over every color.
inline constexpr nexum::core::Rgba8 kChosenCellColor{.r = 255, .g = 255, .b = 255, .a = 255};
inline constexpr nexum::core::Rgba8 kChosenCellEdgeColor{.r = 0, .g = 0, .b = 0, .a = 255};
// The cell of the ground in 3D that is under the pointer: a light over it, which lets the ground show, with a
// line around it.
inline constexpr nexum::core::Rgba8 kPointedCellColor{.r = 255, .g = 255, .b = 255, .a = 70};
inline constexpr nexum::core::Rgba8 kPointedCellEdgeColor{.r = 255, .g = 255, .b = 255, .a = 230};
// The marks of the objects over the map (ObjectMarks.hpp): the color of each kind of mark and of its lines,
// and the light ring and the dark edge around every mark, so they show over every color.
inline constexpr nexum::core::Rgba8 kHeroMarkColor{.r = 255, .g = 235, .b = 0, .a = 255};
inline constexpr nexum::core::Rgba8 kOtherPlayerMarkColor{.r = 0, .g = 230, .b = 240, .a = 255};
inline constexpr nexum::core::Rgba8 kNpcOrMonsterMarkColor{.r = 230, .g = 0, .b = 30, .a = 255};
inline constexpr nexum::core::Rgba8 kMarkRingColor{.r = 255, .g = 255, .b = 255, .a = 255};
inline constexpr nexum::core::Rgba8 kMarkEdgeColor{.r = 0, .g = 0, .b = 0, .a = 255};

// The layers that are on: at first, each one but the cells where only the client walks, which would hide the
// colors under it.
struct LayersOn {
    // The bits of the attributes whose layers are on.
    std::uint8_t attributes = 0xFF;
    bool ground = true;
    bool onlyClientWalks = false;

    friend constexpr bool operator==(LayersOn, LayersOn) noexcept = default;
};

// The color of a cell with this value: with the layer of the cells where only the client walks on, theirs;
// then that of its first attribute whose layer is on, in the order of kAttributeLayers; then that of the
// ground, or, with the ground off, kNoColor.
[[nodiscard]] nexum::core::Rgba8 ColorOfCell(std::uint8_t value, LayersOn layers) noexcept;

// How many cells of a map each layer has, whatever the layers that are on.
struct LayerCounts {
    // Every cell of the map.
    std::size_t cells = 0;
    // The cells with the attribute of each layer of kAttributeLayers, in the same order, also those that show
    // the color of another one. A cell with two attributes is in the counts of both, so the counts together
    // may be more than the cells of the map.
    std::array<std::size_t, kAttributeLayers.size()> attributes{};
    // The cells with none of these attributes, which have the color of the ground with every layer on.
    std::size_t ground = 0;
    std::size_t onlyClientWalks = 0;

    friend constexpr bool operator==(const LayerCounts&, const LayerCounts&) noexcept = default;
};

// Counts the cells of a map, given by their values. It looks at every cell, and a map may have 16 million, so
// it is called once for each map, on a worker (MapOpening.hpp), and never in a frame.
[[nodiscard]] LayerCounts CountLayers(std::span<const std::uint8_t> cells) noexcept;

// Adds to `line` the names of every attribute of a cell with this value, whatever the layers that are on:
// those with a layer in the order of kAttributeLayers, so the first name is the one of the color with every
// layer on, and then the two without one, the mark of a character and the high camera. A value without
// attributes is the common ground, kGroundName. It asks for no memory (INV-13).
void AppendAttributeNames(nexum::debug::LogLine& line, std::uint8_t value) noexcept;

} // namespace mu::maptool
