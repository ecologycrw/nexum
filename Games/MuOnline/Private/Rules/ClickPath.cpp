#include "Mu/Rules/ClickPath.hpp"

#include <cstdint>
#include <utility>

#include "Mu/Rules/WalkNumbers.hpp"
#include "Mu/World/MapAttributes.hpp"

namespace mu::rules {

namespace {

using nexum::gridrpg::GridCell;
using nexum::gridrpg::Path;

[[nodiscard]] bool IsInSafeZone(const WalkGround& ground, GridCell cell) noexcept {
    return (ground.map.At(cell).value_or(0) & std::uint32_t{world::kSafeZone}) != 0;
}

} // namespace

WalkGround::WalkGround(nexum::gridrpg::AttributeGrid cells)
    : map(std::move(cells)), people(map.Size()), finder(map.Size(), kPathRules) {}

Path FindClickPath(WalkGround& ground, GridCell origin, GridCell target) noexcept {
    if (const Path whole = FindWholePath(ground, origin, target); !whole.cells.empty()) {
        return whole;
    }
    const bool isSafe = IsInSafeZone(ground, origin) || IsInSafeZone(ground, target);
    return ground.finder.Find(ground.map, ground.people,
                              {.origin = origin,
                               .target = target,
                               .walk = world::kServerWalkRule,
                               .occupiedBlocks = !isSafe || ground.people.IsOccupied(target),
                               .mostExamined = kMostExaminedForNearest,
                               .acceptsNearest = true});
}

Path FindWholePath(WalkGround& ground, GridCell origin, GridCell target) noexcept {
    return ground.finder.Find(ground.map, ground.people,
                              {.origin = origin,
                               .target = target,
                               .walk = world::kServerWalkRule,
                               .mostExamined = kMostExaminedForTarget});
}

} // namespace mu::rules
