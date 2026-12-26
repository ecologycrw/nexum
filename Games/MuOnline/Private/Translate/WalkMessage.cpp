#include "Mu/Translate/WalkMessage.hpp"

#include <cstdint>

namespace mu::translate {

namespace {

using protocol::dialect::WalkRequest;

// Two steps in each byte, the first one in the high half. With an odd count, the last low half stays 0.
constexpr unsigned kHalfByte = 4;

using DirectionBytes = std::array<std::byte, DirectionBytesOf(world::WalkCommand::kMostSteps)>;

[[nodiscard]] DirectionBytes PackDirections(std::span<const std::uint8_t> directions) noexcept {
    DirectionBytes packed{};
    for (std::size_t step = 0; step < directions.size(); ++step) {
        const auto direction = std::byte{directions[step]};
        packed.at(step / 2) |= step % 2 == 0 ? direction << kHalfByte : direction;
    }
    return packed;
}

} // namespace

nexum::core::Result<std::span<const std::byte>> WriteWalk(const world::WalkCommand& command,
                                                          WalkMessage& message) {
    const std::span<const std::uint8_t> directions = command.Directions();
    const std::size_t packedSize = DirectionBytesOf(directions.size());
    const auto packet = std::span(message).first(WalkRequest::kShape.minimumLength + packedSize);
    const auto writer = WalkRequest::Writer::Create(packet);
    if (!writer) {
        return tl::unexpected(writer.error());
    }
    writer->SetSourceX(command.Source().x);
    writer->SetSourceY(command.Source().y);
    writer->SetStepCount(static_cast<std::uint8_t>(directions.size()));
    writer->SetTargetRotation(directions.back());
    const DirectionBytes packed = PackDirections(directions);
    if (const auto written = writer->SetDirections(std::span(packed).first(packedSize)); !written) {
        return tl::unexpected(written.error());
    }
    return packet;
}

} // namespace mu::translate
