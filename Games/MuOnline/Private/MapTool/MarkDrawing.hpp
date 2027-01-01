#pragma once

// How the marks of the objects look (Mu/MapTool/ObjectMarks.hpp): each kind has its own shape and its own
// color (Mu/MapTool/MapLayers.hpp), with a light ring and a dark edge around it, so the kinds are told apart
// and seen over every color of the map. The panels Map and Ground draw them over their pictures of the map
// (Mu/MapTool/MapPeople.hpp), and the panel "Em volta" beside each name. Under the marks of the map, the way
// of the character and the cell where the player sends it are in its color, with the same dark edge.

#include <span>

#include "Mu/MapTool/MapPicture.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::maptool {

// The mark of an object with its middle at `place`, which goes `radius` pixels from it, RadiusOf(kind) over
// the map: a circle with a dark point in it for the character of the session, a circle for another player and
// a diamond for an NPC or a monster.
void DrawMark(ImDrawList& list, nexum::core::Vec2 place, MarkKind kind, float radius);

// The short line that goes out of a mark to where the object is turned to, in the color of its kind: `toward`
// is the way of a step there on the screen, of any length but 0 (MapPicture::StepSeenFrom). It is drawn
// before the mark, which covers its start.
void DrawFacing(ImDrawList& list, nexum::core::Vec2 place, MarkKind kind, nexum::core::Vec2 toward);

// The line of the way that the character still has (HeroOrders::Way), whose points are of the map in
// `picture`. It stops before a point without a place there, and goes on after it. Nothing for a way without
// points.
void DrawWay(ImDrawList& list, const MapPicture& picture, std::span<const nexum::core::Vec2> way);

// The mark of the cell of the order of the player, with its middle at `place`: a cross, whose arms show
// around the mark of whoever stands there.
void DrawTarget(ImDrawList& list, nexum::core::Vec2 place);

// How far the frames around what is chosen go from it, in pixels. The dark one is the last pixel of them.
inline constexpr float kChosenFrame = 3.0F;

// The two frames around what is chosen, the light one next to it and the dark one around both. Its pixels go
// from `low` up to `high`, which are already outside.
void DrawChosenFrames(ImDrawList& list, nexum::core::Vec2 low, nexum::core::Vec2 high);

} // namespace mu::maptool
