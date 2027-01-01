#include "Mu/Ground/GroundLight.hpp"

#include <cstddef>
#include <span>
#include <string>

#include "Mu/Ground/GroundNumbers.hpp"

namespace mu::ground {

namespace {

constexpr std::string_view kMuMainName = "mumain";
constexpr std::string_view kSource2021Name = "source_2021";

} // namespace

std::string_view NameOf(SlopeLight choice) noexcept {
    return choice == SlopeLight::Source2021 ? kSource2021Name : kMuMainName;
}

SlopeLight SlopeLightNamed(std::string_view name) noexcept {
    return name == kSource2021Name ? SlopeLight::Source2021 : kDefaultSlopeLight;
}

std::optional<nexum::gridrpg::SlopeRule> SlopeRuleOf(SlopeLight choice, std::uint32_t folder) noexcept {
    if (choice != SlopeLight::Source2021) {
        return std::nullopt;
    }
    return folder == kBattleCastleFolder ? kBattleCastleSlopeRule : kSlopeRule;
}

nexum::core::Result<std::vector<nexum::core::Rgba8>> CornerLightsOf(const nexum::core::Image& image,
                                                                    nexum::gridrpg::GridSize map) {
    if (image.Width() != map.columns || image.Height() != map.rows) {
        return nexum::core::MakeError("the image of the light has " + std::to_string(image.Width()) + " x " +
                                      std::to_string(image.Height()) + " pixels, and the map has " +
                                      std::to_string(map.columns) + " x " + std::to_string(map.rows) +
                                      " corners");
    }
    std::vector<nexum::core::Rgba8> lights;
    lights.reserve(map.CellCount());
    // The image goes down from the top, and the map up from y = 0.
    for (std::size_t row = map.rows; row > 0; --row) {
        const std::span<const nexum::core::Rgba8> pixels =
            image.Pixels().subspan((row - 1) * map.columns, map.columns);
        lights.insert(lights.end(), pixels.begin(), pixels.end());
    }
    return lights;
}

} // namespace mu::ground
