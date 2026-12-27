#pragma once

// How the marks of the objects look (Mu/MapTool/ObjectMarks.hpp): each kind has its own shape and its own
// color (Mu/MapTool/MapLayers.hpp), with a light ring and a dark edge around it, so the kinds are told apart
// and seen over every color of the map. The panel Map draws them over the map, and the panel "Em volta"
// beside each name. Under the marks of the map, the way of the character and the cell where the player sends
// it are in its color, with the same dark edge.

#include <span>

#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/World/Directions.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::maptool {

// The mark of an object with its middle at `place`, which goes `radius` pixels from it, RadiusOf(kind) over
// the map: a circle with a dark point in it for the character of the session, a circle for another player and
// a diamond for an NPC or a monster.
void DrawMark(ImDrawList& list, nexum::core::Vec2 place, MarkKind kind, float radius);

// The short line that goes out of a mark to where the object is turned to, in the color of its kind. It is
// drawn before the mark, which covers its start.
void DrawFacing(ImDrawList& list, nexum::core::Vec2 place, MarkKind kind, world::CellStep facing);

// The line from the cell an object came from to its mark (ObjectMark::from), in the color of its kind.
void DrawWalk(ImDrawList& list, nexum::core::Vec2 from, nexum::core::Vec2 to, MarkKind kind);

// The line of the way that the character still has (HeroOrders::Way), whose points are of the map that `view`
// shows. Nothing for a way without points.
void DrawWay(ImDrawList& list, const MapView& view, std::span<const nexum::core::Vec2> way);

// The mark of the cell of the order of the player, with its middle at `place`: a cross, whose arms show
// around the mark of whoever stands there.
void DrawTarget(ImDrawList& list, nexum::core::Vec2 place);

} // namespace mu::maptool
