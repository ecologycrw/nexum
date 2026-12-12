#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::render::ClipRect;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::TextureHandle;

namespace {

// What fills a whole list: every vertex, every index and every command, each command with its share of the
// indices.
struct FullFrame {
    std::vector<OverlayVertex> vertices;
    std::vector<OverlayIndex> indices;
    std::vector<OverlayCommand> commands;
};

FullFrame MakeFullFrame() {
    FullFrame frame;
    for (std::size_t number = 0; number < OverlayList::kMaxVertices; ++number) {
        const auto value = static_cast<float>(number % 64);
        frame.vertices.push_back(OverlayVertex{.position = Vec2{value, value},
                                               .uv = Vec2{0.5F, 0.5F},
                                               .color = Rgba8{.r = 255, .g = 255, .b = 255, .a = 255}});
    }
    for (std::size_t place = 0; place < OverlayList::kMaxIndices; ++place) {
        frame.indices.push_back(static_cast<OverlayIndex>(place % 65'536));
    }
    constexpr std::size_t kShare = OverlayList::kMaxIndices / OverlayList::kMaxCommands;
    for (std::size_t number = 0; number < OverlayList::kMaxCommands; ++number) {
        // Half of the commands reach the vertices above 65,535 through the offset.
        frame.commands.push_back(OverlayCommand{.texture = TextureHandle{.index = 1, .generation = 1},
                                                .clip = ClipRect{.x = 0, .y = 0, .width = 64, .height = 64},
                                                .firstIndex = static_cast<std::uint32_t>(number * kShare),
                                                .indexCount = static_cast<std::uint32_t>(kShare),
                                                .vertexOffset = number % 2 == 0 ? 0U : 65'536U});
    }
    return frame;
}

// Fills the list with the whole frame. Returns whether every part was taken.
bool Fill(OverlayList& list, const FullFrame& frame) {
    bool taken = list.AddVertices(frame.vertices).has_value() && list.AddIndices(frame.indices).has_value();
    for (const OverlayCommand& command : frame.commands) {
        taken = taken && list.AddCommand(command).has_value();
    }
    return taken;
}

// C++ lets the compiler remove a request for memory whose memory is never used, and Clang does it in the
// optimized builds. Writing the address to a volatile object uses it, so the requests the test makes on
// purpose really happen.
const void* volatile gKeptAddress = nullptr;

void KeepAddress(const void* address) noexcept {
    gKeptAddress = address;
}

} // namespace

// INV-13: the list asks for its memory when it is created, and filling it again for each frame never does.
// Creating a list is the control: it shows that the counter sees the memory of the list.
TEST_CASE(
    "[0005-CA-05] filling a full overlay list again for a new frame asks for no memory, and creating one "
    "does") {
    const FullFrame frame = MakeFullFrame();
    OverlayList list;
    REQUIRE(Fill(list, frame));
    REQUIRE(list.Vertices().size() == OverlayList::kMaxVertices);
    REQUIRE(list.Indices().size() == OverlayList::kMaxIndices);
    REQUIRE(list.Commands().size() == OverlayList::kMaxCommands);

    AllocationTally again;
    bool filled = false;
    {
        const AllocationCounter counter;
        for (int round = 0; round < 3; ++round) {
            list.Reset();
            filled = Fill(list, frame);
        }
        again = counter.Tally();
    }
    CHECK(filled);
    CHECK(list.Commands().size() == OverlayList::kMaxCommands);
    CHECK_MESSAGE(again.requests == 0, frame_allocations::DescribeCountedRequests());

    AllocationTally created;
    {
        const AllocationCounter counter;
        const OverlayList another;
        // An empty list still points at the start of each of its three blocks.
        KeepAddress(another.Vertices().data());
        KeepAddress(another.Indices().data());
        KeepAddress(another.Commands().data());
        created = counter.Tally();
    }
    // The vertices, the indices and the commands of the list, each at its capacity.
    CHECK(created.requests >= 3);
    CHECK(created.bytes >= OverlayList::kMaxVertices * sizeof(OverlayVertex) +
                               OverlayList::kMaxIndices * sizeof(OverlayIndex) +
                               OverlayList::kMaxCommands * sizeof(OverlayCommand));
}
