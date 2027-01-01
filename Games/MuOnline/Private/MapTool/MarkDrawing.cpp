#include "MarkDrawing.hpp"

#include <cmath>
#include <cstddef>
#include <optional>

#include "GuiShapes.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace mu::maptool {

using nexum::core::Rgba8;
using nexum::core::Vec2;

namespace {

// How wide the dark edge and the light ring around the color of a mark are.
constexpr float kEdgeWidth = 1.5F;
constexpr float kRingWidth = 1.5F;
// The point in the mark of the character, as a share of the mark.
constexpr float kHeroPoint = 0.25F;
// How far the line of the direction goes out of the mark.
constexpr float kFacingLength = 7.0F;
// How wide the lines are, and how far their dark edge goes at each side.
constexpr float kWayWidth = 2.0F;
constexpr float kFacingWidth = 4.0F;
constexpr float kLineEdge = 1.0F;
// How far the arms of the cross of the target go from its middle along each axis, so their ends are farther
// from it than the marks of the others.
constexpr float kTargetArm = 7.0F;
constexpr float kTargetWidth = 4.0F;

[[nodiscard]] Rgba8 ColorOf(MarkKind kind) noexcept {
    switch (kind) {
    case MarkKind::Hero:
        return kHeroMarkColor;
    case MarkKind::OtherPlayer:
        return kOtherPlayerMarkColor;
    case MarkKind::NpcOrMonster:
        break;
    }
    return kNpcOrMonsterMarkColor;
}

// The shape of a kind, filled, which goes `radius` pixels from its middle.
void FillShape(ImDrawList& list, Vec2 place, MarkKind kind, float radius, Rgba8 color) {
    if (kind == MarkKind::NpcOrMonster) {
        list.AddQuadFilled(ImVec2{place.x, place.y - radius}, ImVec2{place.x + radius, place.y},
                           ImVec2{place.x, place.y + radius}, ImVec2{place.x - radius, place.y},
                           GuiColor(color));
        return;
    }
    list.AddCircleFilled(GuiPlace(place), radius, GuiColor(color));
}

// ImDrawList::AddLine would move the line by half a pixel.
void DrawLine(ImDrawList& list, Vec2 from, Vec2 to, float width, Rgba8 color) {
    list.PathLineTo(GuiPlace(from));
    list.PathLineTo(GuiPlace(to));
    list.PathStroke(GuiColor(color), ImDrawFlags_None, width);
}

// A line of the color with its dark edge.
void DrawEdgedLine(ImDrawList& list, Vec2 from, Vec2 to, float width, Rgba8 color) {
    DrawLine(list, from, to, width + (2.0F * kLineEdge), kMarkEdgeColor);
    DrawLine(list, from, to, width, color);
}

void DrawWayIn(ImDrawList& list, const MapPicture& picture, std::span<const Vec2> way, float width,
               Rgba8 color) {
    const auto stroke = [&list, width, color] { list.PathStroke(GuiColor(color), ImDrawFlags_None, width); };
    const auto goTo = [&list, &picture, &stroke](Vec2 point) {
        if (const std::optional<Vec2> place = picture.SeenAt(point)) {
            list.PathLineTo(GuiPlace(*place));
        } else {
            stroke();
        }
    };
    const int parts = picture.PartsOfStep();
    for (std::size_t index = 0; index < way.size(); ++index) {
        for (int part = 1; part < parts && index > 0; ++part) {
            const Vec2 from = way[index - 1];
            goTo(from + ((way[index] - from) * (static_cast<float>(part) / static_cast<float>(parts))));
        }
        goTo(way[index]);
    }
    stroke();
}

// A frame of `width` pixels around the pixels from `low` up to `high`, which are already outside.
void DrawFrame(ImDrawList& list, Vec2 low, Vec2 high, float width, Rgba8 color) {
    const ImU32 shade = GuiColor(color);
    const ImVec2 outerLow{low.x - width, low.y - width};
    const ImVec2 outerHigh{high.x + width, high.y + width};
    list.AddRectFilled(outerLow, ImVec2{outerHigh.x, low.y}, shade);
    list.AddRectFilled(ImVec2{outerLow.x, high.y}, outerHigh, shade);
    list.AddRectFilled(ImVec2{outerLow.x, low.y}, ImVec2{low.x, high.y}, shade);
    list.AddRectFilled(ImVec2{high.x, low.y}, ImVec2{outerHigh.x, high.y}, shade);
}

// The cross whose arms go `arm` pixels from its middle along each axis.
void DrawCross(ImDrawList& list, Vec2 place, float arm, float width, Rgba8 color) {
    DrawLine(list, place + Vec2{-arm, -arm}, place + Vec2{arm, arm}, width, color);
    DrawLine(list, place + Vec2{-arm, arm}, place + Vec2{arm, -arm}, width, color);
}

} // namespace

void DrawMark(ImDrawList& list, Vec2 place, MarkKind kind, float radius) {
    // The slanted sides of a diamond are nearer to its middle than its corners, so its ring has to be wider
    // at the corners to look as wide as that of a circle.
    const float widen = kind == MarkKind::NpcOrMonster ? std::sqrt(2.0F) : 1.0F;
    FillShape(list, place, kind, radius, kMarkEdgeColor);
    FillShape(list, place, kind, radius - (kEdgeWidth * widen), kMarkRingColor);
    FillShape(list, place, kind, radius - ((kEdgeWidth + kRingWidth) * widen), ColorOf(kind));
    if (kind == MarkKind::Hero) {
        list.AddCircleFilled(GuiPlace(place), radius * kHeroPoint, GuiColor(kMarkEdgeColor));
    }
}

void DrawFacing(ImDrawList& list, Vec2 place, MarkKind kind, Vec2 toward) {
    const float length = std::sqrt((toward.x * toward.x) + (toward.y * toward.y));
    const float reach = (RadiusOf(kind) + kFacingLength) / length;
    // The dark edge goes around the end of the line too.
    const float edge = reach + (kLineEdge / length);
    const Vec2 end{place.x + (toward.x * reach), place.y + (toward.y * reach)};
    DrawEdgedLine(list, place, Vec2{place.x + (toward.x * edge), place.y + (toward.y * edge)}, kFacingWidth,
                  kMarkEdgeColor);
    DrawEdgedLine(list, place, end, kFacingWidth, ColorOf(kind));
}

void DrawWay(ImDrawList& list, const MapPicture& picture, std::span<const Vec2> way) {
    // The edge of the whole line first, so it covers the color of no piece of it.
    DrawWayIn(list, picture, way, kWayWidth + (2.0F * kLineEdge), kMarkEdgeColor);
    DrawWayIn(list, picture, way, kWayWidth, ColorOf(MarkKind::Hero));
}

void DrawTarget(ImDrawList& list, Vec2 place) {
    // The dark edge goes around the ends of the arms too.
    DrawCross(list, place, kTargetArm + kLineEdge, kTargetWidth + (2.0F * kLineEdge), kMarkEdgeColor);
    DrawCross(list, place, kTargetArm, kTargetWidth, ColorOf(MarkKind::Hero));
}

void DrawChosenFrames(ImDrawList& list, Vec2 low, Vec2 high) {
    DrawFrame(list, low, high, kChosenFrame, kChosenCellEdgeColor);
    DrawFrame(list, low, high, kChosenFrame - 1.0F, kChosenCellColor);
}

} // namespace mu::maptool
