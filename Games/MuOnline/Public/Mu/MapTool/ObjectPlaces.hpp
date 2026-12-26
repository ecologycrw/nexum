#pragma once

// Where each object of the session is now (CA-15 of slice 9), only in the development build and with nothing
// of ImGui, for everything of the map tool that shows it: the marks over the map, the panel "Em volta", the
// Inspector and the view that follows the character.
//
// The view of the world only has what the server said: the two ends of a walk. Who walks from cell to cell is
// the online client (OnlineClient::WalkOf), so a place comes from its walks, between the last two ticks, and
// from the view only when there are none. Nothing here changes any of them (INV-01 and INV-04).

#include <cstdint>
#include <optional>

#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace mu::maptool {

// Whether the object with this id is the character of the session.
[[nodiscard]] bool IsHero(const world::Hero& hero, world::ObjectId id) noexcept;

// The cell of the order of the player to the character, until the character stands on it or the order ends in
// another way. The order itself lasts a little longer, until the server answers (rules::HeroWalk::Target).
[[nodiscard]] std::optional<nexum::gridrpg::GridCell> OrderedCellOf(const rules::HeroWalk& hero) noexcept;

struct ObjectPlace {
    // The cell where the object is for the rules: during a step, the one where the step ends.
    nexum::gridrpg::GridCell cell;
    // The point of the map (MapView.hpp) where its middle is: the middle of the cell, or, during a step, the
    // way between the middles of the two cells.
    nexum::core::Vec2 middle;
    // The cell where it goes, while it is not there yet: the one where its walk ends or, for the character
    // with an order of the player, the one of the order, which its last request may not reach.
    std::optional<nexum::gridrpg::GridCell> goal;
    // Only without the walks: the cell from which the server walks it to `cell`, by a way that nobody knows.
    std::optional<nexum::gridrpg::GridCell> cameFrom;
    // The number of the direction it is turned to (Mu/World/Directions.hpp): the one of the step it is on, or
    // of its last one, and, before any step, what the server said, which may be no direction. Nothing for the
    // character before its object is in view, and for one with `cameFrom`, because the server only says the
    // direction before the walk (ObjectStartedWalking).
    std::optional<std::uint8_t> direction;
};

class ObjectPlaces {
public:
    // `world` is the view of the session, or an empty one without a session. `client` is the client that
    // fills it, with the walks, or null: then nobody walks from cell to cell, and whoever the server walks is
    // already in the last cell, as in the proof scene (MapCapture.hpp). Both must outlive this one.
    explicit ObjectPlaces(const world::WorldView& world,
                          const online::OnlineClient* client = nullptr) noexcept;

    // How far the drawing is from the last tick to the next one, from 0 to 1 (nexum::time::TickClock::Alpha).
    // The tool gives it at every frame.
    void SetAlpha(float alpha) noexcept { m_alpha = alpha; }

    [[nodiscard]] ObjectPlace PlaceOf(const world::WorldObject& object) const noexcept;
    // The same for the object with this id, or nothing when it is not in view. The character of the session
    // has a place also before its object comes into view.
    [[nodiscard]] std::optional<ObjectPlace> PlaceOf(world::ObjectId id) const noexcept;

    [[nodiscard]] const world::WorldView& World() const noexcept { return *m_world; }

private:
    // The walk of an object, or null without one. It lasts until the next tick.
    [[nodiscard]] const nexum::gridrpg::GridWalk* WalkOf(world::ObjectId id) const noexcept;
    // The place of the object with this id on its walk.
    [[nodiscard]] ObjectPlace PlaceOn(world::ObjectId id,
                                      const nexum::gridrpg::GridWalk& walk) const noexcept;

    const world::WorldView* m_world;
    const online::OnlineClient* m_client;
    float m_alpha = 0.0F;
};

} // namespace mu::maptool
