#pragma once

// The number in a path of the original game, as in World43/TerrainHeight.OZB, World31/EncTerrain312.att and
// Minimap_World34_Eng.bmd: one rule for every path that has one.

#include <cstdint>
#include <optional>
#include <string_view>

namespace muimport::formats {

// Takes from the start of `text` a number as the game writes one: every decimal digit there, the first one
// not 0 unless it is alone. Nothing, and `text` stays the same, when it does not start with a digit, when a
// number of more digits starts with 0, and when the number does not fit in 32 bits, which is not the one of
// any map (a rule of the Nexum's own). Whether 0 is a number of that path is for the caller to say.
[[nodiscard]] std::optional<std::uint32_t> TakePathNumber(std::string_view& text) noexcept;

} // namespace muimport::formats
