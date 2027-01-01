#pragma once

// The walk of the person that the player moves, ahead of the server. The game asks the server for a path, and
// they walk it at once, before the answer. What the server says is what counts: it lets them go on, ends the
// path earlier or puts them on another cell (INV-01).
//
// The kit does not know what a message is. The game says what the server told in neutral values: a walk
// between two cells (Answer and Obey) or the cell where they are (Place). How many requests may wait, for how
// long and how long a path may be come from the game too (INV-03). The time is counted in ticks, by the calls
// of Advance: no clock is read here (INV-05).

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace nexum::gridrpg {

// A walk that the server told about. It does not tell the cells between the two.
struct ServerWalk {
    GridCell from{};
    GridCell to{};
};

// The numbers of the prediction, which are constants of the game. A path counts the cell it starts from.
struct PredictionLimits {
    // How many requests may wait for an answer at the same time.
    std::size_t mostWaiting = 0;
    // For how many ticks a request may wait.
    std::uint32_t mostTicksWaiting = 0;
    // How many cells the path of a request may have.
    std::size_t mostRequestCells = 0;
    // How many cells any path may have, also the one of a walk that nobody asked for.
    std::size_t mostPathCells = 0;

    // Whether someone can walk with the limits: at least one request at a time, of at least one step.
    [[nodiscard]] constexpr bool AreComplete() const noexcept {
        return mostWaiting > 0 && mostTicksWaiting > 0 && mostRequestCells > 1 &&
               mostPathCells >= mostRequestCells;
    }
};

// What became of a path to ask for. Only the first one changes anything.
enum class AskOutcome : std::uint8_t {
    // They walk the path from the next tick on, and the request waits for its answer. Now the game sends it.
    Asked,
    // As many requests as the limits allow already wait.
    TooManyWaiting,
    // The path has more cells than a request may have.
    TooLong,
    // Nobody can walk the path from where they are: GridWalk::Follow refused it.
    PathRefused,
};

// What a walk that the server told about is.
enum class AnswerOutcome : std::uint8_t {
    // The answer to a request, which changes nothing: the server walks the whole path, or the request had
    // already been replaced by another one.
    Confirmed,
    // The answer to the last request, with an earlier end. They walk to it, also back, and whatever the game
    // wanted beyond it is over.
    Shortened,
    // Not an answer to any request that waits. Nothing changed yet: the game looks for the path and calls
    // Obey.
    Unasked,
};

// How a tick went.
enum class TickOutcome : std::uint8_t {
    // They walked, or stood.
    Walked,
    // A request waited too long. They are back on the last cell that the server confirmed, standing, and no
    // request waits any more.
    GaveUp,
};

// How many requests were asked, and how each one ended. One that still waits, or that waited when the walk
// was stopped, only counts as asked.
struct RequestCounts {
    std::uint32_t asked = 0;
    std::uint32_t confirmed = 0;
    std::uint32_t shortened = 0;
    // The server told another place instead of the answer.
    std::uint32_t corrected = 0;
    // The time ran out, or the server had already answered a later request.
    std::uint32_t unanswered = 0;

    friend constexpr bool operator==(const RequestCounts&, const RequestCounts&) noexcept = default;
};

// The walk of one person with the requests that wait for an answer. They always walk the path of the last
// request: a new one replaces the path, but not the requests before it, which still get their answers.
//
// The answers come in the order of the requests, and the server may leave one out. So a walk is the answer to
// the first request that fits: the one that starts on the same cell and passes by the cell where it ends. The
// ones before it will never have an answer.
class PredictedWalk {
public:
    // Someone who stands on `cell`, where the server has them. The memory is asked for here, once (INV-13).
    // The lengths and the limits have to be complete.
    PredictedWalk(GridCell cell, const StepLengths& lengths, const PredictionLimits& limits);

    // Whether another request may be asked now, as for a new target in the middle of a path.
    [[nodiscard]] bool MayAsk() const noexcept { return m_waiting < m_requests.size(); }

    // Whether they stand, but the server may still have them on another cell, because its answer to the last
    // request came late. It tells about a walk when it begins it, so from the answer on it takes about the
    // time of the walk, and it has them on the last cell from the start of the last step on. A request from
    // here, before that, would start far from where the server has them, and it would put them back there.
    // The count is not exact: the server may still take up to one step more, which has to fit in how far it
    // lets a request start. Never while they walk: a new target in the middle of a path does not wait.
    [[nodiscard]] bool IsServerBehind() const noexcept { return !m_walk.IsWalking() && m_serverWay > 0; }

    // Whether they stand, every request ended and the server has them there too. A longer way that goes in
    // pieces only asks for the next one then. In the tick after they arrive, it still gets what the last step
    // left.
    [[nodiscard]] bool IsSettled() const noexcept {
        return m_waiting == 0 && !m_walk.IsWalking() && !IsServerBehind();
    }

    // Walks the path, which starts from the cell of the walk, and remembers it until its answer. The cells
    // are copied.
    [[nodiscard]] AskOutcome Ask(std::span<const GridCell> cells) noexcept;

    // Asks again for a path that they already walked in another run, as the replay of a recording does, in
    // about the tick in which it was asked there. A tick more or less may have them on another cell, or with
    // requests that had already given up in the other run. So it is an Ask that does not wait for room, where
    // the requests that wait then have no answer, and that has them on the first cell at once
    // (GridWalk::SkipTo). The requests before it still get their answers. The path was already walked, so it
    // is only refused for its size, before anything changes, or by GridWalk::Follow.
    [[nodiscard]] AskOutcome Repeat(std::span<const GridCell> cells) noexcept;

    // The server told that they walk.
    [[nodiscard]] AnswerOutcome Answer(const ServerWalk& walk) noexcept;

    // Does what the server told, when Answer says that nobody asked for it: they are on the first cell at
    // once, and walk the path to the last one. Without a path between the two that fits the limits, they are
    // on the last one at once. No request waits any more.
    void Obey(const ServerWalk& walk, std::span<const GridCell> path) noexcept;

    // The server told where they are: they stand there at once, and no request waits any more.
    void Place(GridCell cell) noexcept;

    // Nobody will answer any more, as when the connection is lost. They stand when the step that already
    // began ends.
    void Stop() noexcept;

    // One tick, which walks `distance`. The game calls it at every tick, after what the server told and the
    // requests of the tick.
    [[nodiscard]] TickOutcome Advance(std::uint32_t distance) noexcept;

    // Where they are, and the way they still have.
    [[nodiscard]] const GridWalk& Walk() const noexcept { return m_walk; }

    [[nodiscard]] const RequestCounts& Counts() const noexcept { return m_counts; }

private:
    // A request that waits. Its cells are in m_cells.
    struct Request {
        std::size_t cellCount = 0;
        std::uint64_t askedAt = 0;
    };

    // The place in m_requests of the request that waits with `before` others before it.
    [[nodiscard]] std::size_t PlaceOf(std::size_t before) const noexcept {
        return (m_first + before) % m_requests.size();
    }
    // The cells of the request on this place of m_requests.
    [[nodiscard]] std::span<GridCell> CellsAt(std::size_t place) noexcept;
    // Forgets the first requests that wait.
    void Drop(std::size_t count) noexcept;
    // Forgets all of them, and the walk that the server was on: from here on, they are where it has them, or
    // nobody asks any more.
    void DropAll() noexcept;
    // How long the way through these cells is until the start of its last step.
    [[nodiscard]] std::uint64_t WayToLastStep(std::span<const GridCell> cells) const noexcept;
    // No request that waits will have an answer.
    void GiveUpOnAll() noexcept;
    // The server told another place, so it will not answer the requests that wait.
    void Overrule() noexcept;
    // Ends the walk along `cells`, the path they are on, at the cell with this index.
    void EndAt(std::span<GridCell> cells, std::size_t end) noexcept;

    PredictionLimits m_limits;
    StepLengths m_lengths;
    GridWalk m_walk;
    // The requests that wait: m_waiting of them, in the order they were asked, from m_first on and around the
    // end. All the room is in use from the start.
    std::vector<Request> m_requests;
    // The cells of each place of m_requests, mostRequestCells for each one.
    std::vector<GridCell> m_cells;
    std::size_t m_first = 0;
    std::size_t m_waiting = 0;
    // The last cell where the server had them, or the end of the last walk it told about.
    GridCell m_confirmed;
    // How many ticks went by.
    std::uint64_t m_tick = 0;
    // How much the server may still have to walk, since its answer to the last request, before the last step
    // of it. 0 without an answer.
    std::uint64_t m_serverWay = 0;
    RequestCounts m_counts;
};

} // namespace nexum::gridrpg
