#include "OtherGame/OtherGame.hpp"

#include "Nexum/Core/Version.hpp"
#include "Nexum/GridRpg/KitIdentity.hpp"

namespace other_game {

namespace {

// In this game, a step by a corner costs more than two by the sides.
constexpr nexum::gridrpg::PathRules kHeroPathRules{.straightCost = 2,
                                                   .diagonalCost = 5,
                                                   .estimate = {},
                                                   .neighbors = {{{.x = 0, .y = 1},
                                                                  {.x = 1, .y = 0},
                                                                  {.x = 0, .y = -1},
                                                                  {.x = -1, .y = 0},
                                                                  {.x = 1, .y = 1},
                                                                  {.x = 1, .y = -1},
                                                                  {.x = -1, .y = 1},
                                                                  {.x = -1, .y = -1}}},
                                                   .firstOrigin = {}};
static_assert(kHeroPathRules.AreComplete());

} // namespace

std::string DescribeFoundation() {
    return std::string(nexum::gridrpg::KitName()) + " " + nexum::core::ToString(nexum::gridrpg::KitVersion());
}

nexum::gridrpg::WalkRule HeroWalkRule() noexcept {
    return {.ignoredBits = kTallGrass, .firstBlocked = 4};
}

nexum::gridrpg::PathRules HeroPathRules() noexcept {
    return kHeroPathRules;
}

std::uint32_t Walker::Frame(nexum::time::Seconds frameTime) noexcept {
    const nexum::time::FrameTicks ticks = m_clock.AdvanceFrame(frameTime);
    m_cell += ticks.count;
    return ticks.count;
}

} // namespace other_game
