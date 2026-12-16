#include "Nexum/Render/OverlayList.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace nexum::render {

namespace {

[[nodiscard]] std::string RoomMessage(std::size_t capacity, std::string_view what, std::size_t more,
                                      std::size_t count) {
    return "the overlay list has room for " + std::to_string(capacity) + " " + std::string(what) + ", and " +
           std::to_string(more) + " more do not fit after its " + std::to_string(count);
}

[[nodiscard]] core::Result<void> CheckClip(const ClipRect& clip) {
    if (clip.width < 0 || clip.height < 0) {
        return core::MakeError("the clip rectangle of an overlay command has a negative width or height: (" +
                               std::to_string(clip.x) + ", " + std::to_string(clip.y) + ", " +
                               std::to_string(clip.width) + ", " + std::to_string(clip.height) + ")");
    }
    return {};
}

// Whether the indices of the command are all among the first `indexCount` of the list. Written so that no
// sum can wrap around.
[[nodiscard]] core::Result<void> CheckIndexRange(const OverlayCommand& command, std::size_t indexCount) {
    if (command.firstIndex > indexCount || command.indexCount > indexCount - command.firstIndex) {
        return core::MakeError("an overlay command takes " + std::to_string(command.indexCount) +
                               " indices from the index " + std::to_string(command.firstIndex) +
                               ", beyond the " + std::to_string(indexCount) + " of the list");
    }
    return {};
}

// Whether every index of the command, with its offset, stands for one of the `vertexCount` vertices of the
// list. The indices are already known to be in the list.
[[nodiscard]] core::Result<void> CheckReach(const OverlayCommand& command,
                                            std::span<const OverlayIndex> indices, std::size_t vertexCount) {
    const std::span<const OverlayIndex> own = indices.subspan(command.firstIndex, command.indexCount);
    const auto vertexOf = [&command](OverlayIndex index) {
        return std::uint64_t{command.vertexOffset} + std::uint64_t{index};
    };
    const auto beyond = std::ranges::find_if(
        own, [&vertexOf, vertexCount](OverlayIndex index) { return vertexOf(index) >= vertexCount; });
    if (beyond == own.end()) {
        return {};
    }
    const auto place = command.firstIndex + static_cast<std::size_t>(beyond - own.begin());
    return core::MakeError("the index at " + std::to_string(place) + " of the overlay list, " +
                           std::to_string(*beyond) + ", stands for the vertex " +
                           std::to_string(vertexOf(*beyond)) + " with the offset " +
                           std::to_string(command.vertexOffset) + " of its command, beyond the " +
                           std::to_string(vertexCount) + " vertices of the list");
}

} // namespace

core::Result<std::uint32_t> OverlayList::AddVertices(std::span<const OverlayVertex> vertices) {
    if (vertices.size() > kMaxVertices - m_vertexCount) {
        return core::MakeError(RoomMessage(kMaxVertices, "vertices", vertices.size(), m_vertexCount));
    }
    const auto first = static_cast<std::uint32_t>(m_vertexCount);
    std::ranges::copy(vertices, m_vertices.begin() + static_cast<std::ptrdiff_t>(m_vertexCount));
    m_vertexCount += vertices.size();
    return first;
}

core::Result<std::uint32_t> OverlayList::AddIndices(std::span<const OverlayIndex> indices) {
    if (indices.size() > kMaxIndices - m_indexCount) {
        return core::MakeError(RoomMessage(kMaxIndices, "indices", indices.size(), m_indexCount));
    }
    const auto first = static_cast<std::uint32_t>(m_indexCount);
    std::ranges::copy(indices, m_indices.begin() + static_cast<std::ptrdiff_t>(m_indexCount));
    m_indexCount += indices.size();
    return first;
}

core::Result<void> OverlayList::AddCommand(const OverlayCommand& command) {
    if (m_commandCount == kMaxCommands) {
        return core::MakeError("the overlay list is full (" + std::to_string(kMaxCommands) + " commands)");
    }
    core::Result<void> checked = CheckClip(command.clip);
    if (checked) {
        checked = CheckIndexRange(command, m_indexCount);
    }
    if (checked) {
        checked = CheckReach(command, Indices(), m_vertexCount);
    }
    if (!checked) {
        return checked;
    }
    m_commands[m_commandCount] = command;
    ++m_commandCount;
    return {};
}

} // namespace nexum::render
