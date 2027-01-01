#include "Mu/MapTool/MapView.hpp"

#include <algorithm>
#include <cmath>

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::GridCell;

namespace {

constexpr float kHalf = 0.5F;

[[nodiscard]] float NearestWhole(float value) noexcept {
    return std::floor(value + kHalf);
}

} // namespace

Vec2 MiddlePointOf(GridCell cell) noexcept {
    return Vec2{static_cast<float>(cell.x) + kHalf, static_cast<float>(cell.y) + kHalf};
}

void MapView::Follow(const AskedMap& asked) noexcept {
    if (asked.state != AskedMapState::Open || !asked.grid) {
        m_opening = 0;
        m_columns = 0;
        m_rows = 0;
        return;
    }
    Show(asked.opening, asked.grid->Columns(), asked.grid->Rows());
}

void MapView::FollowEmpty(std::uint64_t opening) noexcept {
    Show(opening, kEmptySide, kEmptySide);
}

void MapView::Show(std::uint64_t opening, std::int32_t columns, std::int32_t rows) noexcept {
    if (opening == m_opening) {
        return;
    }
    m_opening = opening;
    m_columns = columns;
    m_rows = rows;
    if (HasMap()) {
        ShowWhole();
    }
}

nexum::gridrpg::GridSize MapView::Size() const noexcept {
    return {.columns = static_cast<std::uint16_t>(m_columns), .rows = static_cast<std::uint16_t>(m_rows)};
}

void MapView::SetArea(ScreenArea area) noexcept {
    m_area = area;
    if (HasMap() && (m_whole || m_pixelsPerCell < FarthestPixelsPerCell())) {
        ShowWhole();
    }
}

void MapView::ZoomAround(Vec2 place, float steps) noexcept {
    if (!HasMap()) {
        return;
    }
    const float farthest = FarthestPixelsPerCell();
    const float pixels =
        std::clamp(m_pixelsPerCell * std::pow(kZoomPerStep, steps), farthest, kMostPixelsPerCell);
    if (steps < 0.0F && pixels <= farthest) {
        ShowWhole();
        return;
    }
    if (pixels == m_pixelsPerCell) {
        return;
    }
    const Vec2 point = PointAt(place);
    const Vec2 fromMiddle = place - MiddleOfArea();
    m_pixelsPerCell = pixels;
    m_whole = false;
    PutInTheMiddle(Vec2{point.x - (fromMiddle.x / pixels), point.y + (fromMiddle.y / pixels)});
}

void MapView::SetPixelsPerCell(float pixels) noexcept {
    if (!HasMap()) {
        return;
    }
    const float farthest = FarthestPixelsPerCell();
    if (pixels <= farthest) {
        ShowWhole();
        return;
    }
    m_pixelsPerCell = std::min(pixels, kMostPixelsPerCell);
    m_whole = false;
}

void MapView::MoveBy(Vec2 motion) noexcept {
    if (!HasMap() || m_pixelsPerCell <= 0.0F) {
        return;
    }
    m_whole = false;
    PutInTheMiddle(
        Vec2{m_middle.x - (motion.x / m_pixelsPerCell), m_middle.y + (motion.y / m_pixelsPerCell)});
}

void MapView::CenterOn(GridCell cell) noexcept {
    CenterOn(MiddlePointOf(cell));
}

void MapView::CenterOn(Vec2 point) noexcept {
    if (!HasMap()) {
        return;
    }
    const Vec2 last = MiddlePointOf({.x = m_columns - 1, .y = m_rows - 1});
    m_whole = false;
    PutInTheMiddle(Vec2{std::clamp(point.x, kHalf, last.x), std::clamp(point.y, kHalf, last.y)});
}

Vec2 MapView::PlaceOf(Vec2 point) const noexcept {
    const Vec2 corner = CornerOfMap();
    return Vec2{corner.x + (point.x * m_pixelsPerCell), corner.y - (point.y * m_pixelsPerCell)};
}

Vec2 MapView::MiddleOf(GridCell cell) const noexcept {
    return PlaceOf(MiddlePointOf(cell));
}

std::optional<Vec2> MapView::SeenAt(Vec2 point) const noexcept {
    return PlaceOf(point);
}

std::optional<Vec2> MapView::StepSeenFrom(Vec2 /*point*/, world::CellStep step) const noexcept {
    return Vec2{static_cast<float>(step.x), -static_cast<float>(step.y)};
}

std::optional<GridCell> MapView::CellAt(Vec2 place) const noexcept {
    if (!HasMap() || m_pixelsPerCell <= 0.0F) {
        return std::nullopt;
    }
    const Vec2 point = PointAt(place);
    // Compared before it becomes a whole number, which may not hold a place so far from the map.
    if (!(point.x >= 0.0F && point.y >= 0.0F && point.x < static_cast<float>(m_columns) &&
          point.y < static_cast<float>(m_rows))) {
        return std::nullopt;
    }
    return GridCell{.x = static_cast<std::int32_t>(point.x), .y = static_cast<std::int32_t>(point.y)};
}

CellRange MapView::CellsInArea() const noexcept {
    if (!HasMap() || m_pixelsPerCell <= 0.0F) {
        return {};
    }
    const Vec2 bottomLeft = PointAt(Vec2{m_area.corner.x, m_area.corner.y + m_area.size.y});
    const Vec2 topRight = PointAt(Vec2{m_area.corner.x + m_area.size.x, m_area.corner.y});
    const auto inMap = [](float side, std::int32_t cells) {
        return static_cast<std::int32_t>(std::clamp(side, 0.0F, static_cast<float>(cells)));
    };
    return CellRange{.left = inMap(std::floor(bottomLeft.x), m_columns),
                     .bottom = inMap(std::floor(bottomLeft.y), m_rows),
                     .right = inMap(std::ceil(topRight.x), m_columns),
                     .top = inMap(std::ceil(topRight.y), m_rows)};
}

float MapView::FarthestPixelsPerCell() const noexcept {
    return std::min({m_area.size.x / static_cast<float>(m_columns),
                     m_area.size.y / static_cast<float>(m_rows), kMostPixelsPerCell});
}

Vec2 MapView::MiddleOfArea() const noexcept {
    return m_area.corner + (m_area.size * kHalf);
}

Vec2 MapView::CornerOfMap() const noexcept {
    const Vec2 middle = MiddleOfArea();
    const Vec2 corner{middle.x - (m_middle.x * m_pixelsPerCell), middle.y + (m_middle.y * m_pixelsPerCell)};
    // Only where it helps: rounded at every step of a zoom, the point under the pointer would drift away.
    if (std::floor(m_pixelsPerCell) != m_pixelsPerCell) {
        return corner;
    }
    return Vec2{NearestWhole(corner.x), NearestWhole(corner.y)};
}

Vec2 MapView::PointAt(Vec2 place) const noexcept {
    const Vec2 corner = CornerOfMap();
    return Vec2{(place.x - corner.x) / m_pixelsPerCell, (corner.y - place.y) / m_pixelsPerCell};
}

void MapView::ShowWhole() noexcept {
    m_whole = true;
    m_pixelsPerCell = FarthestPixelsPerCell();
    m_middle = Vec2{static_cast<float>(m_columns), static_cast<float>(m_rows)} * kHalf;
}

void MapView::PutInTheMiddle(Vec2 point) noexcept {
    m_middle = Vec2{std::clamp(point.x, 0.0F, static_cast<float>(m_columns)),
                    std::clamp(point.y, 0.0F, static_cast<float>(m_rows))};
}

} // namespace mu::maptool
