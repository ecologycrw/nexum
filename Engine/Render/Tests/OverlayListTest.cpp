#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::render::ClipRect;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::TextureHandle;

namespace {

// A vertex whose position, coordinate and color all say its number.
OverlayVertex VertexNumber(std::size_t number) {
    const auto value = static_cast<float>(number);
    const auto low = static_cast<std::uint8_t>(number % 256);
    return OverlayVertex{.position = Vec2{value, value + 0.5F},
                         .uv = Vec2{value / 1000.0F, value / 2000.0F},
                         .color = Rgba8{.r = low, .g = 1, .b = 2, .a = 3}};
}

std::vector<OverlayVertex> Vertices(std::size_t first, std::size_t count) {
    std::vector<OverlayVertex> vertices;
    for (std::size_t number = first; number < first + count; ++number) {
        vertices.push_back(VertexNumber(number));
    }
    return vertices;
}

// The indices 0, 1, 2, 0, 1, 2... each below `vertexCount`.
std::vector<OverlayIndex> Indices(std::size_t count, std::size_t vertexCount) {
    std::vector<OverlayIndex> indices;
    for (std::size_t place = 0; place < count; ++place) {
        indices.push_back(static_cast<OverlayIndex>(place % vertexCount));
    }
    return indices;
}

constexpr TextureHandle kTexture{.index = 3, .generation = 1};
constexpr ClipRect kWholeTarget{.x = 0, .y = 0, .width = 64, .height = 64};

OverlayCommand Command(std::uint32_t firstIndex, std::uint32_t indexCount, std::uint32_t vertexOffset) {
    return OverlayCommand{.texture = kTexture,
                          .clip = kWholeTarget,
                          .firstIndex = firstIndex,
                          .indexCount = indexCount,
                          .vertexOffset = vertexOffset};
}

// A list with `vertexCount` vertices and `indexCount` indices, and no command.
OverlayList ListWith(std::size_t vertexCount, std::size_t indexCount) {
    OverlayList list;
    REQUIRE(list.AddVertices(Vertices(0, vertexCount)).has_value());
    REQUIRE(list.AddIndices(Indices(indexCount, vertexCount)).has_value());
    return list;
}

} // namespace

TEST_CASE("a new overlay list is empty, with room for 131072 vertices, 262144 indices and 2048 commands") {
    const OverlayList list;
    CHECK(list.Vertices().empty());
    CHECK(list.Indices().empty());
    CHECK(list.Commands().empty());
    CHECK(OverlayList::kMaxVertices == 131'072);
    CHECK(OverlayList::kMaxIndices == 262'144);
    CHECK(OverlayList::kMaxCommands == 2'048);
    // The layout of the vertex, which a bridge copies without converting, is fixed in the header.
    CHECK(sizeof(OverlayVertex) == 20);
    CHECK(sizeof(OverlayIndex) == 2);
}

TEST_CASE(
    "[0005-CA-05] an overlay list keeps its vertices, indices and commands in order and says where each "
    "group starts") {
    OverlayList list;
    const auto firstVertices = list.AddVertices(Vertices(0, 4));
    REQUIRE(firstVertices.has_value());
    CHECK(*firstVertices == 0);
    const auto secondVertices = list.AddVertices(Vertices(4, 3));
    REQUIRE(secondVertices.has_value());
    CHECK(*secondVertices == 4);
    const auto noVertices = list.AddVertices({});
    REQUIRE(noVertices.has_value());
    CHECK(*noVertices == 7);

    const std::vector<OverlayIndex> square{0, 1, 2, 0, 2, 3};
    const std::vector<OverlayIndex> triangle{0, 1, 2};
    const auto firstIndices = list.AddIndices(square);
    REQUIRE(firstIndices.has_value());
    CHECK(*firstIndices == 0);
    const auto secondIndices = list.AddIndices(triangle);
    REQUIRE(secondIndices.has_value());
    CHECK(*secondIndices == 6);

    // The square on the first four vertices and the triangle on the next three, through the offset.
    const OverlayCommand squareCommand = Command(0, 6, 0);
    const OverlayCommand triangleCommand{.texture = TextureHandle{.index = 9, .generation = 4},
                                         .clip = ClipRect{.x = 8, .y = 8, .width = 16, .height = 16},
                                         .firstIndex = 6,
                                         .indexCount = 3,
                                         .vertexOffset = 4};
    REQUIRE(list.AddCommand(squareCommand).has_value());
    REQUIRE(list.AddCommand(triangleCommand).has_value());

    REQUIRE(list.Vertices().size() == 7);
    for (std::size_t number = 0; number < list.Vertices().size(); ++number) {
        CAPTURE(number);
        CHECK(list.Vertices()[number] == VertexNumber(number));
    }
    CHECK(std::vector(list.Indices().begin(), list.Indices().end()) ==
          std::vector<OverlayIndex>{0, 1, 2, 0, 2, 3, 0, 1, 2});
    REQUIRE(list.Commands().size() == 2);
    CHECK(list.Commands()[0] == squareCommand);
    CHECK(list.Commands()[1] == triangleCommand);
}

TEST_CASE("[0005-CA-05] an overlay list takes vertices and indices up to its room and then refuses more with "
          "the reason, keeping those it has") {
    OverlayList list;
    const auto tooManyVertices = list.AddVertices(Vertices(0, OverlayList::kMaxVertices + 1));
    REQUIRE_FALSE(tooManyVertices.has_value());
    CHECK(tooManyVertices.error().message ==
          "the overlay list has room for 131072 vertices, and 131073 more do not fit after its 0");
    const auto tooManyIndices = list.AddIndices(Indices(OverlayList::kMaxIndices + 1, 1));
    REQUIRE_FALSE(tooManyIndices.has_value());
    CHECK(tooManyIndices.error().message ==
          "the overlay list has room for 262144 indices, and 262145 more do not fit after its 0");
    CHECK(list.Vertices().empty());
    CHECK(list.Indices().empty());

    REQUIRE(list.AddVertices(Vertices(0, OverlayList::kMaxVertices - 2)).has_value());
    const auto overVertices = list.AddVertices(Vertices(0, 3));
    REQUIRE_FALSE(overVertices.has_value());
    CHECK(overVertices.error().message ==
          "the overlay list has room for 131072 vertices, and 3 more do not fit after its 131070");
    const auto lastVertices = list.AddVertices(Vertices(OverlayList::kMaxVertices - 2, 2));
    REQUIRE(lastVertices.has_value());
    CHECK(*lastVertices == OverlayList::kMaxVertices - 2);
    const auto fullVertices = list.AddVertices(Vertices(0, 1));
    REQUIRE_FALSE(fullVertices.has_value());
    CHECK(fullVertices.error().message ==
          "the overlay list has room for 131072 vertices, and 1 more do not fit after its 131072");
    REQUIRE(list.Vertices().size() == OverlayList::kMaxVertices);
    CHECK(list.Vertices().back() == VertexNumber(OverlayList::kMaxVertices - 1));

    REQUIRE(list.AddIndices(Indices(OverlayList::kMaxIndices - 1, 7)).has_value());
    const auto overIndices = list.AddIndices(Indices(2, 7));
    REQUIRE_FALSE(overIndices.has_value());
    CHECK(overIndices.error().message ==
          "the overlay list has room for 262144 indices, and 2 more do not fit after its 262143");
    const std::vector<OverlayIndex> last{65'535};
    REQUIRE(list.AddIndices(last).has_value());
    const auto fullIndices = list.AddIndices(last);
    REQUIRE_FALSE(fullIndices.has_value());
    CHECK(fullIndices.error().message ==
          "the overlay list has room for 262144 indices, and 1 more do not fit after its 262144");
    REQUIRE(list.Indices().size() == OverlayList::kMaxIndices);
    CHECK(list.Indices().back() == 65'535);
}

TEST_CASE("[0005-CA-05] an overlay list takes 2048 commands and then refuses more with the reason") {
    OverlayList list = ListWith(3, 3);
    for (std::size_t number = 0; number < OverlayList::kMaxCommands; ++number) {
        REQUIRE(list.AddCommand(Command(0, 3, 0)).has_value());
    }
    const auto refused = list.AddCommand(Command(0, 3, 0));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the overlay list is full (2048 commands)");
    CHECK(list.Commands().size() == OverlayList::kMaxCommands);
}

TEST_CASE(
    "[0005-CA-05] an overlay command whose clip rectangle has a negative width or height is refused with "
    "the reason") {
    OverlayList list = ListWith(3, 3);
    OverlayCommand narrow = Command(0, 3, 0);
    narrow.clip = ClipRect{.x = 8, .y = 8, .width = -1, .height = 16};
    const auto refusedWidth = list.AddCommand(narrow);
    REQUIRE_FALSE(refusedWidth.has_value());
    CHECK(refusedWidth.error().message ==
          "the clip rectangle of an overlay command has a negative width or height: (8, 8, -1, 16)");

    OverlayCommand low = Command(0, 3, 0);
    low.clip = ClipRect{.x = -4, .y = 2, .width = 16, .height = -16};
    const auto refusedHeight = list.AddCommand(low);
    REQUIRE_FALSE(refusedHeight.has_value());
    CHECK(refusedHeight.error().message ==
          "the clip rectangle of an overlay command has a negative width or height: (-4, 2, 16, -16)");
    CHECK(list.Commands().empty());

    // An empty rectangle draws nothing, and a rectangle that passes the edges of the target is cut there:
    // both are taken.
    OverlayCommand empty = Command(0, 3, 0);
    empty.clip = ClipRect{.x = 8, .y = 8, .width = 0, .height = 0};
    CHECK(list.AddCommand(empty).has_value());
    OverlayCommand outside = Command(0, 3, 0);
    outside.clip = ClipRect{.x = -10, .y = -10, .width = 1000, .height = 1000};
    CHECK(list.AddCommand(outside).has_value());
    CHECK(list.Commands().size() == 2);
}

TEST_CASE("[0005-CA-05] an overlay command whose indices go beyond those of the list is refused with the "
          "reason") {
    OverlayList list = ListWith(4, 12);
    const auto pastTheEnd = list.AddCommand(Command(10, 6, 0));
    REQUIRE_FALSE(pastTheEnd.has_value());
    CHECK(pastTheEnd.error().message ==
          "an overlay command takes 6 indices from the index 10, beyond the 12 of the list");

    const auto startsAfter = list.AddCommand(Command(13, 0, 0));
    REQUIRE_FALSE(startsAfter.has_value());
    CHECK(startsAfter.error().message ==
          "an overlay command takes 0 indices from the index 13, beyond the 12 of the list");

    // Numbers whose sum wraps around 32 bits are refused too.
    constexpr std::uint32_t kMost = std::numeric_limits<std::uint32_t>::max();
    const auto wraps = list.AddCommand(Command(2, kMost, 0));
    REQUIRE_FALSE(wraps.has_value());
    CHECK(wraps.error().message ==
          "an overlay command takes 4294967295 indices from the index 2, beyond the 12 of the list");
    CHECK(list.Commands().empty());

    // The last indices of the list, and no index at its end, are taken.
    CHECK(list.AddCommand(Command(6, 6, 0)).has_value());
    CHECK(list.AddCommand(Command(12, 0, 0)).has_value());
    CHECK(list.Commands().size() == 2);
}

TEST_CASE(
    "[0005-CA-05] an overlay command with an index that stands for a vertex beyond those of the list is "
    "refused with the reason") {
    OverlayList list;
    REQUIRE(list.AddVertices(Vertices(0, 68)).has_value());
    const std::vector<OverlayIndex> indices{0, 1, 2, 0, 66, 1};
    REQUIRE(list.AddIndices(indices).has_value());

    const auto beyond = list.AddCommand(Command(3, 3, 4));
    REQUIRE_FALSE(beyond.has_value());
    CHECK(beyond.error().message ==
          "the index at 4 of the overlay list, 66, stands for the vertex 70 with the "
          "offset 4 of its command, beyond the 68 vertices of the list");

    // The vertex right after the last one is already beyond.
    const auto justBeyond = list.AddCommand(Command(3, 3, 2));
    REQUIRE_FALSE(justBeyond.has_value());
    CHECK(justBeyond.error().message ==
          "the index at 4 of the overlay list, 66, stands for the vertex 68 with the "
          "offset 2 of its command, beyond the 68 vertices of the list");

    // The highest index of 16 bits with the highest offset of 32 bits does not wrap around.
    const std::vector<OverlayIndex> highest{65'535};
    REQUIRE(list.AddIndices(highest).has_value());
    const auto far = list.AddCommand(Command(6, 1, std::numeric_limits<std::uint32_t>::max()));
    REQUIRE_FALSE(far.has_value());
    CHECK(far.error().message ==
          "the index at 6 of the overlay list, 65535, stands for the vertex 4295032830 "
          "with the offset 4294967295 of its command, beyond the 68 vertices of the list");
    CHECK(list.Commands().empty());

    // Up to the last vertex, it is taken.
    CHECK(list.AddCommand(Command(3, 3, 1)).has_value());
    CHECK(list.Commands().size() == 1);
}

TEST_CASE(
    "[0005-CA-05] the vertex offset lets an overlay list pass 65,536 vertices with indices of 16 bits") {
    constexpr std::size_t kVertices = 70'000;
    OverlayList list;
    REQUIRE(list.AddVertices(Vertices(0, kVertices)).has_value());
    // The last three vertices of the list: 69,997 to 69,999, through the offset 65,536.
    const std::vector<OverlayIndex> indices{4'461, 4'462, 4'463};
    REQUIRE(list.AddIndices(indices).has_value());
    REQUIRE(list.AddCommand(Command(0, 3, 65'536)).has_value());
    const OverlayCommand& command = list.Commands().front();
    const auto vertexAt = [&list, &command](std::size_t place) {
        return list.Vertices()[std::size_t{command.vertexOffset} + std::size_t{list.Indices()[place]}];
    };
    CHECK(vertexAt(command.firstIndex) == VertexNumber(69'997));
    CHECK(vertexAt(command.firstIndex + 2) == VertexNumber(kVertices - 1));
}

TEST_CASE("an overlay list starts over for a new frame") {
    OverlayList list = ListWith(5, 6);
    REQUIRE(list.AddCommand(Command(0, 6, 0)).has_value());

    list.Reset();
    CHECK(list.Vertices().empty());
    CHECK(list.Indices().empty());
    CHECK(list.Commands().empty());

    // The new frame starts again at the first place, and the old indices no longer count.
    const auto firstVertex = list.AddVertices(Vertices(7, 1));
    REQUIRE(firstVertex.has_value());
    CHECK(*firstVertex == 0);
    CHECK(list.Vertices()[0] == VertexNumber(7));
    const auto oldIndices = list.AddCommand(Command(0, 3, 0));
    REQUIRE_FALSE(oldIndices.has_value());
    CHECK(oldIndices.error().message ==
          "an overlay command takes 3 indices from the index 0, beyond the 0 of the list");
}
