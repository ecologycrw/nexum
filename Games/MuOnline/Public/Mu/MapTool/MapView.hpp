#pragma once

// What the panel of the map shows of a map (the plan of slice 8, "A ferramenta do mapa"), only in the
// development build and with nothing of ImGui: the map that is open, how near it is seen, the point of it in
// the middle of the panel and the layers of color that are on; and the conversion between the cells of the
// map and the places of the screen, which everything drawn over the map uses (MapPicture.hpp).
//
// A point of the map is counted in cells, from its corner: the cell (x, y) goes from the point (x, y) to the
// point (x + 1, y + 1). X grows to the right and Y grows up, as in the game without the turn of its camera.
// A place of the screen is in pixels of the target, which grow down. With a whole number of pixels for each
// cell, the corner of the map is at a whole pixel, so the edges of the cells never cut one. The view supposes
// nothing about the size of the map: a side has from 1 to 4,096 cells (INV-12), and a map without cells is no
// map. Only the place of a map without a grid (FollowEmpty) has a size of its own.

#include <cstdint>
#include <optional>

#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPicture.hpp"
#include "Mu/World/Directions.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

// A rectangle of the screen, by its top-left corner.
struct ScreenArea {
    nexum::core::Vec2 corner;
    nexum::core::Vec2 size;
};

// The columns from `left` and the rows from `bottom`, up to `right` and `top`, which are already outside.
struct CellRange {
    std::int32_t left = 0;
    std::int32_t bottom = 0;
    std::int32_t right = 0;
    std::int32_t top = 0;
};

// The point of the map in the middle of a cell.
[[nodiscard]] nexum::core::Vec2 MiddlePointOf(nexum::gridrpg::GridCell cell) noexcept;

class MapView final : public MapPicture {
public:
    // The nearest view. The farthest one shows the whole map in its area, or is this one for a map so small
    // that it fits there this near.
    static constexpr float kMostPixelsPerCell = 32.0F;
    // The view from which the lines between the cells show.
    static constexpr float kPixelsPerCellOfLines = 8.0F;
    // How much nearer one step of the wheel goes.
    static constexpr float kZoomPerStep = 1.25F;
    // The side of the place without a grid: as many cells as the byte of a cell of the server numbers
    // (world::Cell).
    static constexpr std::int32_t kEmptySide = 256;

    // Shows the map that was asked for last (MapOpening::Asked): whole, when it is another opening than the
    // one shown, and as it was, when it is the same. A map that is not open is no map, and so nothing of the
    // one before stays.
    void Follow(const AskedMap& asked) noexcept;
    // Shows the empty place of a map whose grid did not open, with this opening (AskedMap::opening): whole,
    // when it is another opening than the one shown. It has kEmptySide cells to each side, so every cell that
    // the server may say has a place in it.
    void FollowEmpty(std::uint64_t opening) noexcept;
    [[nodiscard]] bool HasMap() const noexcept { return m_columns > 0 && m_rows > 0; }
    // The columns and the rows of the map; none without one.
    [[nodiscard]] nexum::gridrpg::GridSize Size() const noexcept;

    // Where the map is drawn, which the panel gives at every frame. A map that was whole in the middle of the
    // area before is whole in the new one, and so is one that would be farther than the farthest view of it.
    void SetArea(ScreenArea area) noexcept;
    [[nodiscard]] ScreenArea Area() const noexcept { return m_area; }

    // Goes nearer by `steps` steps of the wheel, or farther when they are negative, between the two limits.
    // The point of the map at `place` stays there, up to the half pixel by which the corner of the map may be
    // rounded, with two exceptions: the farthest view always puts the whole map in the middle, and the middle
    // of the area is always a point of the map (MoveBy).
    void ZoomAround(nexum::core::Vec2 place, float steps) noexcept;
    // Goes to this many pixels for each cell, between the two limits, around the middle of the area.
    void SetPixelsPerCell(float pixels) noexcept;
    // Moves the map with a drag of the pointer, in pixels of the screen, as far as the middle of the area is
    // still a point of the map: the map is never lost.
    void MoveBy(nexum::core::Vec2 motion) noexcept;
    // Puts the middle of a cell in the middle of the area, or that of the nearest cell of the map.
    void CenterOn(nexum::gridrpg::GridCell cell) noexcept;
    // The same for a point of the map, such as the one of whoever is between two cells. One farther out than
    // the middles of the cells at the edge of the map gives the nearest of them.
    void CenterOn(nexum::core::Vec2 point) noexcept;

    [[nodiscard]] float PixelsPerCell() const noexcept { return m_pixelsPerCell; }
    [[nodiscard]] bool ShowsLines() const noexcept { return m_pixelsPerCell >= kPixelsPerCellOfLines; }

    // Where a point of the map is on the screen, inside the area or not.
    [[nodiscard]] nexum::core::Vec2 PlaceOf(nexum::core::Vec2 point) const noexcept;
    // Where the middle of a cell is, inside the area and the map or not.
    [[nodiscard]] nexum::core::Vec2 MiddleOf(nexum::gridrpg::GridCell cell) const noexcept;
    // For what is drawn over the map: every point has a place (PlaceOf), a step goes up on the screen as on
    // the map, and a line on the map is straight on the screen.
    [[nodiscard]] std::optional<nexum::core::Vec2> SeenAt(nexum::core::Vec2 point) const noexcept override;
    [[nodiscard]] std::optional<nexum::core::Vec2> StepSeenFrom(nexum::core::Vec2 point,
                                                                world::CellStep step) const noexcept override;
    [[nodiscard]] int PartsOfStep() const noexcept override { return 1; }
    // The cell of the map at a place of the screen, or nothing when the map is not there.
    [[nodiscard]] std::optional<nexum::gridrpg::GridCell> CellAt(nexum::core::Vec2 place) const noexcept;
    // The cells of the map that the area shows, whole or in part.
    [[nodiscard]] CellRange CellsInArea() const noexcept;

    // The layers of color that are on. They stay when another map opens.
    [[nodiscard]] LayersOn Layers() const noexcept { return m_layers; }
    void SetLayers(LayersOn layers) noexcept { m_layers = layers; }

private:
    void Show(std::uint64_t opening, std::int32_t columns, std::int32_t rows) noexcept;
    [[nodiscard]] float FarthestPixelsPerCell() const noexcept;
    [[nodiscard]] nexum::core::Vec2 MiddleOfArea() const noexcept;
    // Where the corner of the map is, the point (0, 0): at a whole pixel when a cell has a whole number of
    // them.
    [[nodiscard]] nexum::core::Vec2 CornerOfMap() const noexcept;
    [[nodiscard]] nexum::core::Vec2 PointAt(nexum::core::Vec2 place) const noexcept;
    void ShowWhole() noexcept;
    // Puts the point of the map in the middle of the area, or the nearest one that the map has.
    void PutInTheMiddle(nexum::core::Vec2 point) noexcept;

    // The opening of the map shown (AskedMap::opening), and the size of the map; 0 without one.
    std::uint64_t m_opening = 0;
    std::int32_t m_columns = 0;
    std::int32_t m_rows = 0;
    ScreenArea m_area;
    // The point of the map in the middle of the area.
    nexum::core::Vec2 m_middle;
    float m_pixelsPerCell = 0.0F;
    // Whether the view is the farthest one, with the map in the middle, and follows the size of the area.
    bool m_whole = true;
    LayersOn m_layers;
};

} // namespace mu::maptool
