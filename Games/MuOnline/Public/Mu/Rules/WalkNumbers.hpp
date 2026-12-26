#pragma once

// The numbers of the walk of the MU, which the kit takes as data (Nexum/GridRpg/Movement): how the original
// client looks for a path, how much of a path goes in one request, how long a step takes on the server and
// how long an answer may take.
//
// Each number says where it comes from. "The spec" is the spec of the protocol of the M2 of the knowledge
// center (section 8.2), base c405ae907 of the client and b53c704c6 of the server.

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "Mu/World/WalkCommand.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace mu::rules {

// How the client compares the ways to a cell (the spec, the table of the search of the client): the costs of
// a step, the estimate of what is left, the order of the neighbors, and no path out of the column 0 nor of
// the row 0.
inline constexpr nexum::gridrpg::PathRules kPathRules{
    .straightCost = 5,
    .diagonalCost = 7,
    .estimate = {.added = 1, .numerator = 3, .denominator = 4, .cornerCountsAsSide = true},
    .neighbors = {{{.x = -1, .y = -1},
                   {.x = 0, .y = -1},
                   {.x = 1, .y = -1},
                   {.x = -1, .y = 0},
                   {.x = 1, .y = 0},
                   {.x = -1, .y = 1},
                   {.x = 0, .y = 1},
                   {.x = 1, .y = 1}}},
    .firstOrigin = {.x = 1, .y = 1}};
static_assert(kPathRules.AreComplete());

// How many cells each of the two searches of a click may examine (the spec, "1ª busca" and "2ª busca"): the
// one for the target, and the one for the cell nearest to it.
inline constexpr std::uint32_t kMostExaminedForTarget = 500;
inline constexpr std::uint32_t kMostExaminedForNearest = 50;

// How many steps go in one request (the spec, "Caminho enviado"). The client walks one more than it asks for,
// and the Nexum does not.
inline constexpr std::size_t kMostRequestSteps = 13;

// The pace. A step takes 100 × its distance in cells ÷ the speed × 40 ms, and nobody is slower than 12 (the
// reference spec, I.13.8; PlayerMovement.cs of OpenMU, GetStepDelay). A tick is 40 ms, so it walks the speed,
// and a step is 100 or 100 × the square root of 2 long. Here all three are multiplied by 1000, to count in
// whole numbers. For now, everybody has this pace (TD-0080).
inline constexpr nexum::gridrpg::StepLengths kStepLengths{.straight = 100'000, .diagonal = 141'421};
inline constexpr std::uint32_t kWalkedPerTick = 12'000;
static_assert(kStepLengths.AreComplete());
static_assert(nexum::time::kTickDuration == std::chrono::milliseconds{40});

// The limits of the walk ahead of the server. How many requests may wait and for how long are rules of the
// Nexum (the plan of slice 9, "O andar no módulo MU"): the 10 seconds are the ones of the other answers that
// the session waits for (TD-0027). There is room for any walk that a command can carry, because a recording
// may have one that is longer than the requests of the game (HeroWalk::Repeat). A path never has more cells
// than its search examined.
inline constexpr nexum::gridrpg::PredictionLimits kPredictionLimits{
    .mostWaiting = 4,
    .mostTicksWaiting = static_cast<std::uint32_t>(std::chrono::seconds{10} / nexum::time::kTickDuration),
    .mostRequestCells = world::WalkCommand::kMostCells,
    .mostPathCells = kMostExaminedForTarget};
static_assert(kPredictionLimits.AreComplete());
static_assert(kMostRequestSteps <= world::WalkCommand::kMostSteps);
static_assert(kMostExaminedForNearest <= kMostExaminedForTarget);

// The most steps that the server walks at a time: 15 of a player, by the format of the request, and 16 of a
// monster (the spec, section 8; Monster.cs of OpenMU, WalkToAsync).
inline constexpr std::size_t kMostStepsOfServer = 16;

// How many cells the path of somebody else may have, counting the one it starts from (WalksInView.hpp). Twice
// the steps of the server leave room to go around walls and people. On a longer way, they would arrive long
// after the server has them there. A rule of the Nexum.
inline constexpr std::size_t kMostPathCellsOfOthers = (2 * kMostStepsOfServer) + 1;

} // namespace mu::rules
