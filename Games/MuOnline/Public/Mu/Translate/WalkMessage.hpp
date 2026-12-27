#pragma once

// The request to walk (C1 D4), written from the neutral command of the game (Mu/World/WalkCommand.hpp). The
// layout comes from the protocol spec of the knowledge center
// (docs/specs/protocolo/protocolo-106-3-m2.md, sections 8, "WalkRequest", and 8.1, "Montar o WalkRequest a
// partir de um caminho") and from the finding 2026-11-22-direcoes-do-walkrequest.md: the count of the steps
// in the low half of its byte and the rotation in the high half; and then two steps in each byte, the first
// one in the high half. The rotation is the direction of the last step.

#include <array>
#include <cstddef>
#include <span>

#include "Mu/Protocol/Dialect/World.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::translate {

// How many bytes the directions of this many steps take.
[[nodiscard]] constexpr std::size_t DirectionBytesOf(std::size_t steps) noexcept {
    return (steps + 1) / 2;
}

// Room for the longest request, of 15 steps.
using WalkMessage = std::array<std::byte, protocol::dialect::WalkRequest::kShape.minimumLength +
                                              DirectionBytesOf(world::WalkCommand::kMostSteps)>;

// Writes the plain request at the start of `message`, and gives the bytes of it that are the packet.
[[nodiscard]] nexum::core::Result<std::span<const std::byte>> WriteWalk(const world::WalkCommand& command,
                                                                        WalkMessage& message);

} // namespace mu::translate
