#pragma once

// The map of the session in the map tool (CA-14 of slice 8; the plan, "A ferramenta do mapa"), only in the
// development build and with nothing of ImGui: it opens the map where the character is, keeps the character
// in the middle of the view while the tool follows it, and puts an object there when a panel asks. The map
// seen from above and the ground in 3D (CA-20 of slice 10) follow it, or not, together. It reads the view of
// the world and the places of the objects (ObjectPlaces.hpp), and never changes them (INV-04).
//
// The number of the map and the cells come from the server (INV-12): a map without a grid in the cache is
// refused by the opening, with the reason, and a cell outside the map puts the nearest one in the middle.

#include <cstdint>
#include <optional>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

class SessionMap {
public:
    // How near a map of the session opens: the objects around the character stand apart, and the panel shows
    // more cells to each side than the server puts in view.
    static constexpr float kPixelsPerCell = 16.0F;

    // All three must outlive this one.
    SessionMap(const ObjectPlaces& places, MapOpening& opening, MapView& view) noexcept;

    // Opens the map of the character when the view of the world gets it, or gets another one: the base grid
    // of the folder of the map (world::MapFolderOf), never one of a state of it. Today a server only says the
    // map at the entry in the world, because the translation does not have the packet of the change of map
    // yet (TD-0078). The tool calls it at every frame, after the ticks and before the panels draw. A map of
    // another folder, which somebody opened from the list, stays open, and the tool no longer follows the
    // character.
    void FollowWorld();

    // Whether the map that was asked for last is the one where the character is, in any of its states, so the
    // cells of the objects are cells of it.
    [[nodiscard]] bool ShowsObjects() const noexcept;

    // The same, but not for one of its states, whose cells are not the ones where it walks: whether the map
    // that was asked for last is the one where the character walks, also while its cells are not there.
    [[nodiscard]] bool ShowsMapOfHero() const noexcept;

    // The cells of the map where the character walks, or null: with another map (ShowsMapOfHero), and while
    // that one is being read or was refused. The pointer lasts until another map is asked for.
    [[nodiscard]] const nexum::gridrpg::AttributeGrid* GridOfHero() const noexcept;

    // Whether the view and the camera keep to the character: from the entry in the world on, until a drag of
    // the map or of the ground, an object that is shown (ShowObject) or a map of another folder.
    [[nodiscard]] bool FollowsHero() const noexcept { return m_followsHero; }
    // To follow it again also opens its map again, when another one is there.
    void SetFollowsHero(bool follows);

    // Puts an object in the middle of the view, and the camera over it, where it is now, on the map of the
    // character, which opens again when another one is there. They then stay there, and no longer follow the
    // character, unless it is the object.
    void ShowObject(world::ObjectId id);

    // Moves the view to where it has to be, once it has the map and its area. The panel of the map calls it
    // at every frame, after the pointer, so a zoom keeps the character in the middle too. While the character
    // walks, the map slides under its mark.
    void PlaceView() noexcept;

    // The same for the camera over the ground, which the panel of the ground calls at every frame that shows
    // one, after the pointer. While the character walks, the camera goes with it, at the point between the
    // two cells where it is in this frame.
    void PlaceCamera(GroundView& view) noexcept;

    // The view of the session, or an empty one without a session, and where each object of it is now.
    [[nodiscard]] const world::WorldView& World() const noexcept { return m_places->World(); }
    [[nodiscard]] const ObjectPlaces& Places() const noexcept { return *m_places; }

private:
    // The numbers of the base grid of the map of the character, which is in the world.
    [[nodiscard]] assets::AttributeGridNumbers MapOfHero() const noexcept;
    void OpenMapOfHero();
    // An object to show once, in the view and under the camera, each of which may be shown later.
    void AskToShow(world::ObjectId id) noexcept;
    // Where the object to show is, or the character while it is followed, or nothing to move to. What was to
    // be shown once is then done.
    [[nodiscard]] std::optional<ObjectPlace> TakePlace(std::optional<world::ObjectId>& toShow) const noexcept;

    const ObjectPlaces* m_places;
    MapOpening* m_opening;
    MapView* m_view;
    // The map of the character that was opened last; nothing before it enters the world.
    std::optional<std::uint16_t> m_map;
    bool m_followsHero = true;
    // The object that the next PlaceView puts in the middle, once, and the one of the next PlaceCamera.
    std::optional<world::ObjectId> m_toShow;
    std::optional<world::ObjectId> m_toShowOnGround;
    // The opening of the last map that PlaceView saw (AskedMap::opening).
    std::uint64_t m_placedOpening = 0;
};

} // namespace mu::maptool
