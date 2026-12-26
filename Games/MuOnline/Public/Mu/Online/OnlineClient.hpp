#pragma once

// The client on its way to the world and in it, with the server behind its contract
// (Mu/Online/ServerAdapter.hpp, ADR 0035): the queue of the events, the view of the world (Mu/World), the
// walk of the hero (Mu/Rules/HeroWalk.hpp, ADR 0056), the ones of everybody else in view
// (Mu/Rules/WalksInView.hpp) and the time asked in the world, each in its step of the frame
// (docs/ARCHITECTURE.md, "O quadro"). Step 2 takes the events of the server, without applying them; step 3
// runs the wall clocks of the server; each tick applies the events, in the order they came, repeats the
// commands of a recorded session or gives the server the ones of the player, walks, and tells the server that
// it ended. The client does not know where the events come from or where the commands go, and it never reads
// a clock: each call brings the monotonic time of the frame.
//
// The view of the world is only what the server said. What the client plays from it, the cell where each one
// is now and the way they still have, is in the walks, and never goes to the view (INV-01).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Rules/ClickPath.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Rules/WalksInView.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::online {

enum class OnlineStatus : std::uint8_t {
    Running,
    // In the world for the time that was asked.
    StayedLongEnough,
    // The server ended without a failure, as a replay that reached its end.
    ServerEnded,
    // The server ended with an error, which the log already has.
    Failed,
};

// What became of an order of the player to walk. Only the first one changes anything.
enum class OrderOutcome : std::uint8_t {
    // The hero goes from the next tick on.
    Taken,
    // The hero is not in the world yet, or the session is over.
    NotInWorld,
    // The server takes no order, as a replay (ServerAdapter::TakesOrders).
    ServerTakesNone,
    // The client does not have the map of the hero (SetMapOfHero).
    NoMap,
};

class OnlineClient {
public:
    // `server` and `log` must outlive the client. `stay` is how long to stay in the world before the status
    // says so; empty, the client stays until it is closed.
    OnlineClient(ServerAdapter& server, nexum::debug::Logger& log, std::optional<nexum::time::Seconds> stay);

    // Starts the server.
    void Start(nexum::time::Seconds now);

    // Step 2 of the frame: takes the events of the server for the next tick, and notes the entry in the
    // world.
    void TakeEvents(nexum::time::Seconds now);

    // Step 3 of the frame: the wall clocks of the server.
    void AdvanceClock(nexum::time::Seconds now);

    // Whether the hero is in the world and nobody gave the client their map yet. It is asked again after the
    // hero goes to another map.
    [[nodiscard]] bool NeedsMapOfHero() const noexcept { return m_heroWalk && !m_ground; }

    // Takes the cells of the map where the hero is, out of the ticks, because it asks for memory. Only the
    // first ones count, until the hero goes to another map: the map never changes in the middle of an order.
    void SetMapOfHero(nexum::gridrpg::AttributeGrid cells);

    // The player orders the hero to go to a cell of their map, at any time. The order goes in the next tick,
    // in place of the one before. Right after the entry in the world, it waits until the server shows the
    // hero on the map.
    [[nodiscard]] OrderOutcome OrderWalk(nexum::gridrpg::GridCell target) noexcept;

    // What OrderWalk would answer now, without any order, for who says why the hero does not walk.
    [[nodiscard]] OrderOutcome CheckOrder() const noexcept;

    // Each tick, whole: its events, the commands, the steps, who is on each cell, and its end. `now` is the
    // time of the frame, here and in the parts of the tick below. The ticks may go on after the end of the
    // session: the hero then only ends the step that already began, and the others go to where the server had
    // already said.
    void Tick(nexum::time::Seconds now);

    // The start of the tick: applies the events, in the order they came (INV-01). An event of an epoch older
    // than the one of the server is dropped and counted instead, and the log says so once in the tick.
    void ApplyEvents();

    // After the events: the hero repeats the commands of a recorded session, when the server has some for
    // this tick, without looking for a path. Without the hero, or without their map, the tick has them too.
    void RepeatCommands();

    // The end of the tick: when it had events or commands, tells the server how many and how the view ended
    // up. Without it, the last events are neither recorded nor checked by a replay.
    void EndTick(nexum::time::Seconds now);

    [[nodiscard]] OnlineStatus Status(nexum::time::Seconds now) const noexcept;

    // One line about the session: the time in the world, the words of the server and the objects in view.
    [[nodiscard]] std::string Summary(nexum::time::Seconds now) const;

    // One line about the walk of the hero since they entered the world: the cells that they walked, the
    // requests that left, how each one ended and the corrections of their position. A request that still
    // waited for its answer is counted apart, so the numbers add up to the ones that left. Empty when the
    // hero was never in the world.
    [[nodiscard]] std::string WalkSummary() const;

    [[nodiscard]] const world::WorldView& View() const noexcept { return m_view; }
    // The walk of the hero, ahead of the server, or null before they are in the world.
    [[nodiscard]] const rules::HeroWalk* WalkOfHero() const noexcept {
        return m_heroWalk ? &*m_heroWalk : nullptr;
    }
    // How many times the server put the hero on a cell with a correction, since they entered the world, as
    // the counts of their walk (HeroWalk::Counts). One correction may end several requests, or none.
    [[nodiscard]] std::uint32_t CorrectionsOfHero() const noexcept { return m_correctionsOfHero; }
    // Where an object in view is now, or the hero, with the way that they still have; null for one that is
    // not in view. It lasts until the next tick.
    [[nodiscard]] const nexum::gridrpg::GridWalk* WalkOf(world::ObjectId id) const noexcept;
    // The events taken and not yet applied.
    [[nodiscard]] std::size_t PendingEvents() const noexcept { return m_events.Count(); }
    // The events that the ticks dropped for an older epoch, since the start.
    [[nodiscard]] std::uint64_t DroppedEvents() const noexcept { return m_droppedEvents; }

private:
    // What the walks do with an event that the view already has.
    void FollowEvent(const world::WorldEvent& event);
    // The server said that an object walks, or that it stands on a cell.
    void FollowWalk(world::ObjectId id, const nexum::gridrpg::ServerWalk& told);
    void FollowPlace(world::ObjectId id, nexum::gridrpg::GridCell cell);
    // The walk of the hero, or null when the object is another one.
    [[nodiscard]] rules::HeroWalk* HeroWalkOf(world::ObjectId id) noexcept;
    // The map of the hero, or null without it.
    [[nodiscard]] rules::WalkGround* Ground() noexcept { return m_ground ? &*m_ground : nullptr; }

    // The commands of the tick: the next request of the order of the player, when there is one to send.
    void GiveCommands(nexum::time::Seconds now);
    // Whether the walk through these cells left.
    [[nodiscard]] bool SendWalk(std::span<const nexum::gridrpg::GridCell> cells, nexum::time::Seconds now);
    // The steps of the tick.
    void AdvanceWalks() noexcept;
    // Marks on the map of the hero the cell where each object in view is now, but not the one of the hero.
    void MarkPeople() noexcept;

    ServerAdapter* m_server;
    nexum::debug::Logger* m_log;
    world::EventQueue m_events;
    world::WorldView m_view;
    // Born when the hero enters the world, and again at each entry.
    std::optional<rules::HeroWalk> m_heroWalk;
    // Whether the server showed the hero on the map since their data came. It puts them there some messages
    // after the data, always shows them, and until then it ignores a request to walk (sections 6.12 and 8.2
    // of the protocol spec). So an order waits for it: a request that left before would have no answer, or
    // the entry of the hero, who stands, would look like the refusal of it.
    bool m_isHeroOnMap = false;
    std::uint32_t m_correctionsOfHero = 0;
    // The requests of the walk of the hero that did not leave, which its counts have as asked.
    std::uint32_t m_requestsNotSent = 0;
    // The ones of the other objects in view.
    rules::WalksInView m_otherWalks;
    // The map where the hero walks, and its number on the server.
    std::optional<rules::WalkGround> m_ground;
    std::uint16_t m_mapOfGround = 0;
    std::optional<nexum::time::Seconds> m_stay;
    std::optional<nexum::time::Seconds> m_enteredWorld;
    std::uint64_t m_droppedEvents = 0;
    // What the tick had so far.
    TickCounts m_tick;
};

} // namespace mu::online
