#pragma once

// The ground of a map in 3D as the picture that the marks go over (MapPicture.hpp; CA-21 of slice 10; the
// plan, "A ferramenta do mapa"), only in the development build and with nothing of ImGui: where a point of
// the map is on the screen, at the height of the ground there, and which cell is under the pointer. It is of
// one frame: it uses what the camera sees in it (GroundSight), so a mark never shakes over the ground.
//
// What covers a point, such as a hill between it and the camera, is not looked at: whoever is behind a hill
// has a place, and the mark goes over the hill.

#include <array>
#include <cstddef>
#include <optional>

#include "Mu/MapTool/GroundView.hpp"
#include "Mu/MapTool/MapPicture.hpp"
#include "Mu/World/Directions.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace mu::maptool {

// Whether a mark at this point of the map, in cells, stands on the ground that is drawn. Not outside the map,
// nor in a cell without ground, which the last column and the last row are too; and neither in a cell of the
// special height, far above the ground around it. `cells` has the attributes of the map, or is null while
// nobody has them: then no cell is known to be without ground.
[[nodiscard]] bool IsOnGround(const nexum::gridrpg::HeightGrid& heights,
                              const nexum::gridrpg::AttributeGrid* cells, nexum::core::Vec2 point) noexcept;

// The part of a cell that faces the camera, by its corners on the screen, around it.
struct CellSeen {
    std::array<nexum::core::Vec2, 4> corners{};
    // Four, or three when only one of its two triangles faces the camera. Two triangles meet between the
    // first corner and the third.
    std::size_t count = 0;
};

class GroundPicture final : public MapPicture {
public:
    // All of them must outlive this one. `cells` may be null (IsOnGround).
    GroundPicture(const GroundSight& sight, const nexum::gridrpg::HeightGrid& heights,
                  const nexum::gridrpg::AttributeGrid* cells) noexcept
        : m_sight(&sight), m_heights(&heights), m_cells(cells) {}

    // The place of whoever stands there, at the height of their feet (HeightGrid::HeightAt). Nothing for a
    // point that is not on the ground (IsOnGround), and for one that the camera does not draw: behind it, or
    // nearer or farther than its two planes. A point beside the area has its place, outside it.
    [[nodiscard]] std::optional<nexum::core::Vec2> SeenAt(nexum::core::Vec2 point) const noexcept override;
    // A step goes along the level of the point, whatever the ground ahead.
    [[nodiscard]] std::optional<nexum::core::Vec2> StepSeenFrom(nexum::core::Vec2 point,
                                                                world::CellStep step) const noexcept override;
    // The ground bends at the edges of the cells, and inside them.
    [[nodiscard]] int PartsOfStep() const noexcept override { return 4; }

    // The cell of the ground at a place of the screen: the first one that the line of sight meets, as far as
    // the mouse of the game reaches (ground::kMouseReach). Nothing outside the area, where no ground is, and
    // beyond the reach. A cell of the map that is not drawn counts, as in the original.
    [[nodiscard]] std::optional<nexum::gridrpg::GridCell> CellAt(nexum::core::Vec2 place) const noexcept;

    // A cell on the ground that is drawn, from its corner (x, y) to (x + 1, y), (x + 1, y + 1) and (x, y +
    // 1). Where the ground goes down away from the camera, as on the far bank of a river, a triangle has its
    // back to it, and is left out: it would be drawn over the other one. Nothing when both have, for a cell
    // without its four corners, and when the camera does not draw one of them.
    [[nodiscard]] std::optional<CellSeen> CellOnGround(nexum::gridrpg::GridCell cell) const noexcept;

private:
    // The place of a point of the world, or nothing when the camera does not draw it.
    [[nodiscard]] std::optional<nexum::core::Vec2> PlaceOf(const nexum::core::DVec3& point) const noexcept;
    // Whoever stands at this point of the map.
    [[nodiscard]] nexum::core::DVec3 FeetAt(nexum::core::Vec2 point) const noexcept;

    const GroundSight* m_sight;
    const nexum::gridrpg::HeightGrid* m_heights;
    const nexum::gridrpg::AttributeGrid* m_cells;
};

} // namespace mu::maptool
