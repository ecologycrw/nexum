#include "Mu/MapTool/GroundPicture.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"

namespace mu::maptool {

using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GroundHit;
using nexum::gridrpg::HeightGrid;

namespace {

constexpr double kCellSide = ground::kHeightRules.cellSide;

// Whether a triangle of the ground shows its upper side, by its corners on the screen in the order of a cell:
// seen from above, they go counterclockwise, and Y goes down on the screen.
[[nodiscard]] bool FacesCamera(Vec2 first, Vec2 second, Vec2 third) noexcept {
    const Vec2 along = second - first;
    const Vec2 across = third - first;
    return (along.x * across.y) - (along.y * across.x) < 0.0F;
}

} // namespace

bool IsOnGround(const HeightGrid& heights, const AttributeGrid* cells, Vec2 point) noexcept {
    // Compared before it becomes a whole number, which may not hold a place so far from the map.
    const nexum::gridrpg::GridSize size = heights.Size();
    if (!(point.x >= 0.0F && point.y >= 0.0F && point.x < static_cast<float>(size.columns) &&
          point.y < static_cast<float>(size.rows))) {
        return false;
    }
    const GridCell cell{.x = static_cast<std::int32_t>(point.x), .y = static_cast<std::int32_t>(point.y)};
    if (!heights.GroundOf(cell) || heights.IsSpecialAt(point * ground::kHeightRules.cellSide)) {
        return false;
    }
    const std::uint8_t attributes = cells != nullptr ? cells->At(cell).value_or(0) : std::uint8_t{0};
    return (attributes & world::kNoGround) == 0;
}

std::optional<Vec2> GroundPicture::SeenAt(Vec2 point) const noexcept {
    return IsOnGround(*m_heights, m_cells, point) ? PlaceOf(FeetAt(point)) : std::nullopt;
}

std::optional<Vec2> GroundPicture::StepSeenFrom(Vec2 point, world::CellStep step) const noexcept {
    const DVec3 feet = FeetAt(point);
    const std::optional<Vec2> here = PlaceOf(feet);
    // Half a step, so it ends beside the mark also where the camera is near.
    const std::optional<Vec2> there = PlaceOf(
        feet + (DVec3{static_cast<double>(step.x), static_cast<double>(step.y), 0.0} * (kCellSide / 2.0)));
    return here && there ? std::optional(*there - *here) : std::nullopt;
}

std::optional<GridCell> GroundPicture::CellAt(Vec2 place) const noexcept {
    const nexum::render::ClipRect area = m_sight->area;
    const Vec2 inside = place - Vec2{static_cast<float>(area.x), static_cast<float>(area.y)};
    const std::optional<DVec3> farthest =
        m_sight->camera.PointSeenAt(inside, ImageOf(area), ground::kMouseReach);
    if (!farthest) {
        return std::nullopt;
    }
    const std::optional<GroundHit> hit =
        FindGround(*m_heights, {.start = m_sight->camera.Eye(), .end = *farthest});
    return hit ? std::optional(hit->cell) : std::nullopt;
}

std::optional<CellSeen> GroundPicture::CellOnGround(GridCell cell) const noexcept {
    const std::optional<nexum::gridrpg::CellGround> ground = m_heights->GroundOf(cell);
    if (!ground) {
        return std::nullopt;
    }
    const DVec3 corner = DVec3{static_cast<double>(cell.x), static_cast<double>(cell.y), 0.0} * kCellSide;
    const std::array<DVec3, 4> around{corner + DVec3{0.0, 0.0, ground->corner},
                                      corner + DVec3{kCellSide, 0.0, ground->cornerAlongX},
                                      corner + DVec3{kCellSide, kCellSide, ground->cornerAcross},
                                      corner + DVec3{0.0, kCellSide, ground->cornerAlongY}};
    std::array<Vec2, 4> places{};
    for (std::size_t index = 0; index < around.size(); ++index) {
        const std::optional<Vec2> place = PlaceOf(around[index]);
        if (!place) {
            return std::nullopt;
        }
        places[index] = *place;
    }
    const bool first = FacesCamera(places[0], places[1], places[2]);
    const bool second = FacesCamera(places[0], places[2], places[3]);
    if (first && second) {
        return CellSeen{.corners = places, .count = 4};
    }
    if (first) {
        return CellSeen{.corners = {places[0], places[1], places[2]}, .count = 3};
    }
    if (second) {
        return CellSeen{.corners = {places[0], places[2], places[3]}, .count = 3};
    }
    return std::nullopt;
}

std::optional<Vec2> GroundPicture::PlaceOf(const DVec3& point) const noexcept {
    const DVec3 clip = nexum::core::ProjectPoint(m_sight->viewProjection, point);
    // Before the near plane it is below 0, and after the far one, above 1, as is everything behind the
    // camera, which the division by its depth would put on the wrong side of the screen. Written so that a
    // number that is not a number does not pass either.
    if (!(clip.z >= 0.0 && clip.z <= 1.0)) {
        return std::nullopt;
    }
    return Vec2{static_cast<float>((1.0 + clip.x) / 2.0 * m_sight->target.width),
                static_cast<float>((1.0 - clip.y) / 2.0 * m_sight->target.height)};
}

DVec3 GroundPicture::FeetAt(Vec2 point) const noexcept {
    const Vec2 place = point * ground::kHeightRules.cellSide;
    return {place.x, place.y, m_heights->HeightAt(place)};
}

} // namespace mu::maptool
