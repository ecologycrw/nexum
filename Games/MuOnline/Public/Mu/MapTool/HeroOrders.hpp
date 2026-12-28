#pragma once

// The orders of the player to the character on the map tool (CA-12 and CA-14 of slice 9), only in the
// development build and with nothing of ImGui: the click that has it walk to a cell, why it does not walk
// with one, and the way and the cell that the map shows. With the round of --walk (WalkRound.hpp), it is the
// only part of the tool that changes the session, and only through the order of the online client
// (OnlineClient::OrderWalk): the character walks in the ticks, and the server says where it is (INV-01).

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::maptool {

// Why the character does not walk with a click on the map.
enum class WalkRefusal : std::uint8_t {
    NoSession,
    // It is not in the world yet.
    NotInWorldYet,
    SessionOver,
    // In a replay, it repeats what the recording has.
    Replay,
    // The map that is open is not the one where it is.
    OtherMap,
    // The grid of its map is missing: the client never got it, and nobody looks for a way without it, or the
    // map was read again and refused, as when muimport makes the cache again while the tool is open.
    NoGrid,
    // The map that is open is the one of its folder in another state, with other cells than the ones where it
    // walks (SessionMap::ShowsMapOfHero).
    OtherState,
};

class HeroOrders {
public:
    // `client` is the one of the session, or null without one. `session` is the map of the same session. Both
    // must outlive this one. The memory is asked for here, once (INV-13).
    HeroOrders(online::OnlineClient* client, const SessionMap& session);

    // The player orders the character to go to a cell of the map that is open, in place of the order before.
    // When it cannot walk, nothing changes but the reason that Refusal gives.
    void WalkTo(nexum::gridrpg::GridCell target) noexcept;

    // Takes the way that the character has now, on the map that `view` shows, and forgets a refusal whose
    // reason is over. The panel of the map calls it at every frame, before it shows them.
    void Follow(const MapView& view) noexcept;

    // Why the last order was refused, until another one is taken or that is no longer the reason.
    [[nodiscard]] std::optional<WalkRefusal> Refusal() const noexcept { return m_refusal; }

    // The way that the character still has, as points of the map: from the one of its mark, by the middle of
    // each cell, to the last one that it knows, which may be before the cell of the order. Empty when it
    // stands, and when the map does not have one of the cells, which in a replay come from outside (INV-12).
    [[nodiscard]] std::span<const nexum::core::Vec2> Way() const noexcept { return m_way; }

    // The cell of the order of the player (OrderedCellOf), or nothing. A replay has none: a recording has the
    // ways that were asked for, and not the clicks.
    [[nodiscard]] std::optional<nexum::gridrpg::GridCell> Target() const noexcept;

private:
    [[nodiscard]] std::optional<WalkRefusal> WhyNot() const noexcept;
    // Adds the middles of these cells to the way, and says whether the map has all of them.
    [[nodiscard]] bool AddToWay(std::span<const nexum::gridrpg::GridCell> cells,
                                const MapView& view) noexcept;

    online::OnlineClient* m_client;
    const SessionMap* m_session;
    std::optional<WalkRefusal> m_refusal;
    // With room for the longest way from the start.
    std::vector<nexum::core::Vec2> m_way;
};

} // namespace mu::maptool
