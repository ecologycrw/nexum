#pragma once

// The light of the ground of a map of the MU, for the grid of the kit (Nexum/GridRpg/Light): the light of
// each corner, from the image of the map, and the rule for its slopes, which the player chooses. The numbers
// are in GroundNumbers.hpp.
//
// "The spec" is the one of the ground of a map of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md), base c405ae907 of the client. The two choices are a decision of
// the owner (ADR 0057).

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"

namespace mu::ground {

// Whether the slopes that face away from the sun are darker, in the Classic look (the spec, section 6.4).
enum class SlopeLight : std::uint8_t {
    // As MuMain shows a map: they are not, and the light is the one of the image alone.
    MuMain,
    // As the code of 2021 works it out: they are.
    Source2021,
};

inline constexpr SlopeLight kDefaultSlopeLight = SlopeLight::MuMain;

// The name of a choice in the settings of the player: "mumain" and "source_2021".
[[nodiscard]] std::string_view NameOf(SlopeLight choice) noexcept;

// The choice of that name, or the default one for a name that no choice has. Whoever reads the settings sees
// that the name was unknown because NameOf gives another one back, and says so in the log.
[[nodiscard]] SlopeLight SlopeLightNamed(std::string_view name) noexcept;

// The rule for the slopes of a map, by the number of its folder (world::MapFolderOf), or none when they do
// not change the light. It depends only on the choice and on this map, and never on the maps before it (the
// spec, section 6.4, "Regras"). A choice that does not exist is the default one.
[[nodiscard]] std::optional<nexum::gridrpg::SlopeRule> SlopeRuleOf(SlopeLight choice,
                                                                   std::uint32_t folder) noexcept;

// The light of each corner of a map, row by row from y = 0, from the image of its light, which has one pixel
// for each corner and the row y = 0 at the bottom (the spec, section 6.1). Returns an error when the image
// does not have the size of the map (INV-12).
[[nodiscard]] nexum::core::Result<std::vector<nexum::core::Rgba8>>
CornerLightsOf(const nexum::core::Image& image, nexum::gridrpg::GridSize map);

} // namespace mu::ground
