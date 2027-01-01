// The parts of the ground of a map (CA-18 of slice 10): which cells each one has, their corners, the box
// around it, what is not drawn and what is refused. Which of them a camera sees is in ViewVolumeTest.cpp. The
// numbers are of the tests alone (GroundMaps.hpp).
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"

namespace {

using ground_test::GridOf;
using ground_test::kOneBit;
using ground_test::kSide;
using ground_test::kSpecial;
using ground_test::LevelMap;
using ground_test::Map;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundCorner;
using nexum::gridrpg::GroundCover;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::kGroundPartSide;
using nexum::gridrpg::MakeGroundParts;
using nexum::gridrpg::WorldBox;

// What a game would say of a map: the first texture everywhere, with nothing on top.
struct Cover {
    explicit Cover(GridSize size)
        : m_size(size), surfaces(size.CellCount(), CellSurface{.hasGround = true}),
          topAlphas(size.CellCount()), steps{{0.5F, 0.25F}, {0.125F, 1.0F}, {2.0F, 0.0625F}} {}

    [[nodiscard]] CellSurface& At(GridCell cell) { return surfaces.at(m_size.PlaceOf(cell)); }
    [[nodiscard]] std::uint8_t& AlphaAt(GridCell corner) { return topAlphas.at(m_size.PlaceOf(corner)); }

    [[nodiscard]] GroundCover View() const {
        return {.surfaces = surfaces, .topAlphas = topAlphas, .textureSteps = steps};
    }

    GridSize m_size;
    std::vector<CellSurface> surfaces;
    std::vector<std::uint8_t> topAlphas;
    std::vector<Vec2> steps;
};

[[nodiscard]] std::vector<GroundPart> PartsOf(const HeightGrid& heights, const Cover& cover) {
    auto parts = MakeGroundParts(heights, cover.View());
    REQUIRE_MESSAGE(parts.has_value(), (parts ? "" : parts.error().message));
    return *std::move(parts);
}

// The four corners of a cell that is drawn, or none.
[[nodiscard]] std::vector<GroundCorner> CornersOf(const std::vector<GroundPart>& parts, GridCell cell) {
    for (const GroundPart& part : parts) {
        for (std::size_t first = 0; first < part.corners.size(); first += 4) {
            if (part.corners[first].column == cell.x && part.corners[first].row == cell.y) {
                const auto start = part.corners.begin() + static_cast<std::ptrdiff_t>(first);
                return {start, start + 4};
            }
        }
    }
    return {};
}

void CheckRefused(const HeightGrid& heights, const Cover& cover, std::string_view reason) {
    const auto parts = MakeGroundParts(heights, cover.View());
    REQUIRE_FALSE(parts.has_value());
    CHECK(parts.error().message == reason);
}

} // namespace

TEST_CASE(
    "[0010-CA-18] a ground is divided in parts of 16 x 16 cells, and each cell but the ones of the last "
    "column and of the last row is in one of them") {
    // 34 columns: two whole parts and one of a single column, because the last one is not drawn. 17 rows: one
    // whole part, and the row after it is the last one.
    constexpr GridSize kSize{.columns = 34, .rows = 17};
    const std::vector<GroundPart> parts = PartsOf(GridOf(LevelMap(kSize, 5.0F)), Cover(kSize));
    REQUIRE(parts.size() == 3);
    CHECK(parts[0].firstCell == GridCell{.x = 0, .y = 0});
    CHECK(parts[1].firstCell == GridCell{.x = 16, .y = 0});
    CHECK(parts[2].firstCell == GridCell{.x = 32, .y = 0});
    CHECK(parts[0].corners.size() == std::size_t{4} * 16 * 16);
    CHECK(parts[1].corners.size() == std::size_t{4} * 16 * 16);
    CHECK(parts[2].corners.size() == std::size_t{4} * 16);

    // Each cell once, by its first corner, and in the part where it should be.
    std::map<std::pair<int, int>, int> drawn;
    for (const GroundPart& part : parts) {
        for (std::size_t first = 0; first < part.corners.size(); first += 4) {
            const int x = part.corners[first].column;
            const int y = part.corners[first].row;
            ++drawn[{x, y}];
            CHECK(x / kGroundPartSide * kGroundPartSide == part.firstCell.x);
            CHECK(y / kGroundPartSide * kGroundPartSide == part.firstCell.y);
        }
    }
    CHECK(drawn.size() == std::size_t{33} * 16);
    for (const auto& [cell, times] : drawn) {
        CHECK(times == 1);
        CHECK(cell.first < 33);
        CHECK(cell.second < 16);
    }

    // With one row more, there is a second row of parts, of a single row of cells each.
    constexpr GridSize kTaller{.columns = 34, .rows = 18};
    const std::vector<GroundPart> more = PartsOf(GridOf(LevelMap(kTaller)), Cover(kTaller));
    REQUIRE(more.size() == 6);
    CHECK(more[3].firstCell == GridCell{.x = 0, .y = 16});
    CHECK(more[3].corners.size() == std::size_t{4} * 16);
    CHECK(more[5].firstCell == GridCell{.x = 32, .y = 16});
    CHECK(more[5].corners.size() == 4);
}

TEST_CASE("[0010-CA-18] the corners of a cell go around it, each with its height, its places in the two "
          "textures and how much of the top is seen") {
    constexpr GridSize kSize{.columns = 20, .rows = 6};
    Map map = LevelMap(kSize);
    map.heights[kSize.PlaceOf({.x = 17, .y = 3})] = 1.0F;
    map.heights[kSize.PlaceOf({.x = 18, .y = 3})] = 2.0F;
    map.heights[kSize.PlaceOf({.x = 18, .y = 4})] = 3.0F;
    map.heights[kSize.PlaceOf({.x = 17, .y = 4})] = 4.0F;
    Cover cover(kSize);
    cover.At({.x = 17, .y = 3}) = CellSurface{
        .hasGround = true, .baseTexture = 1, .topTexture = 2, .baseMoves = true, .topMoves = false};
    cover.AlphaAt({.x = 17, .y = 3}) = 10;
    cover.AlphaAt({.x = 18, .y = 3}) = 20;
    cover.AlphaAt({.x = 18, .y = 4}) = 30;
    cover.AlphaAt({.x = 17, .y = 4}) = 40;
    const std::vector<GroundPart> parts = PartsOf(GridOf(map), cover);

    // By hand, with cells of 8: a cell takes 1/8 x 1 of the texture 1, and 2 x 1/16 of the texture 2.
    const auto corner = [](Vec3 position, Vec2 baseUv, Vec2 topUv, std::uint16_t column, std::uint16_t row,
                           std::uint8_t alpha) {
        return GroundCorner{.position = position,
                            .baseUv = baseUv,
                            .topUv = topUv,
                            .column = column,
                            .row = row,
                            .baseTexture = 1,
                            .topTexture = 2,
                            .topAlpha = alpha,
                            .baseMoves = true,
                            .topMoves = false};
    };
    const std::vector<GroundCorner> expected{
        corner({136.0F, 24.0F, 1.0F}, {2.125F, 3.0F}, {34.0F, 0.1875F}, 17, 3, 10),
        corner({144.0F, 24.0F, 2.0F}, {2.25F, 3.0F}, {36.0F, 0.1875F}, 18, 3, 20),
        corner({144.0F, 32.0F, 3.0F}, {2.25F, 4.0F}, {36.0F, 0.25F}, 18, 4, 30),
        corner({136.0F, 32.0F, 4.0F}, {2.125F, 4.0F}, {34.0F, 0.25F}, 17, 4, 40)};
    CHECK(CornersOf(parts, {.x = 17, .y = 3}) == expected);

    // The cell beside it, on the same corners, has only the first texture: the top repeats it and is never
    // seen, whatever the alphas say and whatever the game says of a top that is not there.
    cover.At({.x = 18, .y = 3}).topMoves = true;
    const std::vector<GroundCorner> beside = CornersOf(PartsOf(GridOf(map), cover), {.x = 18, .y = 3});
    REQUIRE(beside.size() == 4);
    for (const GroundCorner& each : beside) {
        CHECK(each.baseTexture == 0);
        CHECK(each.topTexture == 0);
        CHECK(each.topUv == each.baseUv);
        CHECK(each.topAlpha == 0);
        CHECK_FALSE(each.baseMoves);
        CHECK_FALSE(each.topMoves);
    }
    CHECK(beside[0].position == Vec3{144.0F, 24.0F, 2.0F});
    CHECK(beside[0].baseUv == Vec2{9.0F, 0.75F});

    // With a top that moves over a base that does not.
    cover.At({.x = 18, .y = 3}).topTexture = 1;
    const std::vector<GroundCorner> moving = CornersOf(PartsOf(GridOf(map), cover), {.x = 18, .y = 3});
    REQUIRE(moving.size() == 4);
    CHECK_FALSE(moving[2].baseMoves);
    CHECK(moving[2].topMoves);
    CHECK(moving[3].topAlpha == 30);
}

TEST_CASE("[0010-CA-18] a cell without ground is in no part, and a part without any cell does not exist") {
    constexpr GridSize kSize{.columns = 40, .rows = 40};
    const HeightGrid heights = GridOf(LevelMap(kSize));
    Cover cover(kSize);
    cover.At({.x = 3, .y = 4}).hasGround = false;
    // The whole part in the middle, but for one cell of it.
    for (std::int32_t y = 16; y < 32; ++y) {
        for (std::int32_t x = 16; x < 32; ++x) {
            cover.At({.x = x, .y = y}).hasGround = x == 20 && y == 21;
        }
    }
    const std::vector<GroundPart> parts = PartsOf(heights, cover);
    REQUIRE(parts.size() == 9);
    CHECK(parts[0].corners.size() == std::size_t{4} * 255);
    CHECK(CornersOf(parts, {.x = 3, .y = 4}).empty());
    CHECK(CornersOf(parts, {.x = 4, .y = 4}).size() == 4);
    CHECK(parts[4].firstCell == GridCell{.x = 16, .y = 16});
    CHECK(parts[4].corners.size() == 4);
    // Only around the cell that is left.
    CHECK(parts[4].box == WorldBox{.least = {160.0F, 168.0F, 0.0F}, .most = {168.0F, 176.0F, 0.0F}});

    // Without that one either, the part is gone.
    cover.At({.x = 20, .y = 21}).hasGround = false;
    const std::vector<GroundPart> fewer = PartsOf(heights, cover);
    REQUIRE(fewer.size() == 8);
    CHECK(fewer[4].firstCell == GridCell{.x = 32, .y = 16});

    // Nothing filled in, and maps with no cell between four corners.
    for (CellSurface& surface : cover.surfaces) {
        surface = CellSurface{};
    }
    CHECK(PartsOf(heights, cover).empty());
    for (const GridSize small : {GridSize{.columns = 0, .rows = 0}, GridSize{.columns = 1, .rows = 5},
                                 GridSize{.columns = 5, .rows = 1}}) {
        CHECK(PartsOf(GridOf(LevelMap(small)), Cover(small)).empty());
    }
}

TEST_CASE("[0010-CA-18] the box of a part is around what is drawn of it, with the special height, and no "
          "larger") {
    constexpr GridSize kSize{.columns = 33, .rows = 17};
    Map map = LevelMap(kSize, 5.0F);
    // In the first part: a hill, a hollow, and a peak in the middle of a hole of 2 x 2 cells, which no drawn
    // cell touches.
    map.heights[kSize.PlaceOf({.x = 2, .y = 2})] = 19.0F;
    map.heights[kSize.PlaceOf({.x = 9, .y = 3})] = -7.0F;
    map.heights[kSize.PlaceOf({.x = 6, .y = 12})] = 500.0F;
    Cover cover(kSize);
    for (const GridCell cell :
         {GridCell{.x = 5, .y = 11}, {.x = 6, .y = 11}, {.x = 5, .y = 12}, {.x = 6, .y = 12}}) {
        cover.At(cell).hasGround = false;
    }
    std::vector<GroundPart> parts = PartsOf(GridOf(map), cover);
    REQUIRE(parts.size() == 2);
    CHECK(parts[0].box == WorldBox{.least = {0.0F, 0.0F, -7.0F}, .most = {128.0F, 128.0F, 19.0F}});
    CHECK(parts[1].box == WorldBox{.least = {128.0F, 0.0F, 5.0F}, .most = {256.0F, 128.0F, 5.0F}});

    // A corner on the line between the two parts is of both. In a special cell, its own height does not
    // count.
    map.heights[kSize.PlaceOf({.x = 16, .y = 5})] = 900.0F;
    map.attributes[kSize.PlaceOf({.x = 16, .y = 5})] = kOneBit;
    parts = PartsOf(GridOf(map), cover);
    REQUIRE(parts.size() == 2);
    CHECK(parts[0].box == WorldBox{.least = {0.0F, 0.0F, -7.0F}, .most = {128.0F, 128.0F, kSpecial}});
    CHECK(parts[1].box == WorldBox{.least = {128.0F, 0.0F, 5.0F}, .most = {256.0F, 128.0F, kSpecial}});
    const std::vector<GroundCorner> special = CornersOf(parts, {.x = 16, .y = 5});
    REQUIRE(special.size() == 4);
    CHECK(special[0].position == Vec3{16.0F * kSide, 5.0F * kSide, kSpecial});
    CHECK(special[1].position == Vec3{17.0F * kSide, 5.0F * kSide, 5.0F});
}

TEST_CASE(
    "[0010-CA-18] a texture is at the same place at the far end of a large map, for the two cells beside "
    "each corner") {
    // 0.3 has no exact number in binary, so a place added up cell by cell would drift.
    constexpr GridSize kSize{.columns = 300, .rows = 3};
    Cover cover(kSize);
    cover.steps[0] = {0.3F, 0.7F};
    const std::vector<GroundPart> parts = PartsOf(GridOf(LevelMap(kSize)), cover);
    const std::vector<GroundCorner> before = CornersOf(parts, {.x = 255, .y = 1});
    const std::vector<GroundCorner> after = CornersOf(parts, {.x = 256, .y = 1});
    REQUIRE(before.size() == 4);
    REQUIRE(after.size() == 4);
    CHECK(before[1].baseUv == after[0].baseUv);
    CHECK(before[2].baseUv == after[3].baseUv);
    CHECK(after[0].baseUv == Vec2{static_cast<float>(256 * double{0.3F}), 0.7F});
}

TEST_CASE("[0010-CA-18] a ground without one surface and one alpha for each cell, with a step that is not "
          "finite or with a texture that is not there is refused, with the reason") {
    constexpr GridSize kSize{.columns = 4, .rows = 3};
    const HeightGrid heights = GridOf(LevelMap(kSize));
    const Cover whole(kSize);
    CHECK(MakeGroundParts(heights, whole.View()).has_value());

    Cover cover = whole;
    cover.surfaces.pop_back();
    CheckRefused(heights, cover, "a ground of 4 x 3 needs 12 surfaces, one for each cell, not 11");
    cover = whole;
    cover.surfaces.emplace_back();
    CheckRefused(heights, cover, "a ground of 4 x 3 needs 12 surfaces, one for each cell, not 13");
    cover = whole;
    cover.topAlphas.pop_back();
    CheckRefused(heights, cover, "a ground of 4 x 3 needs 12 alphas, one for each corner, not 11");

    for (const float number :
         {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        cover = whole;
        cover.steps[1].x = number;
        CheckRefused(heights, cover, "the step of the texture 1 is not a finite number");
        cover = whole;
        cover.steps[2].y = number;
        CheckRefused(heights, cover, "the step of the texture 2 is not a finite number");
    }

    // The last texture is still one of them, at the base and on top.
    cover = whole;
    cover.At({.x = 2, .y = 1}).baseTexture = 2;
    cover.At({.x = 1, .y = 1}).topTexture = 2;
    CHECK(MakeGroundParts(heights, cover.View()).has_value());
    cover.At({.x = 2, .y = 1}).baseTexture = 3;
    CheckRefused(heights, cover, "the cell (2, 1) has the texture 3, and there are 3 textures");
    cover.At({.x = 1, .y = 1}).topTexture = 255;
    CheckRefused(heights, cover, "the cell (1, 1) has the texture 255, and there are 3 textures");

    // What is not drawn is not looked at: a cell without ground, and the ones of the last column and row.
    cover.At({.x = 2, .y = 1}).hasGround = false;
    cover.At({.x = 1, .y = 1}).hasGround = false;
    cover.At({.x = 3, .y = 1}).baseTexture = 200;
    cover.At({.x = 1, .y = 2}).baseTexture = 200;
    CHECK(MakeGroundParts(heights, cover.View()).has_value());

    // A game may have as many textures as one byte can name.
    cover = whole;
    cover.steps.assign(256, Vec2{1.0F, 1.0F});
    cover.At({.x = 1, .y = 1}).baseTexture = 255;
    cover.At({.x = 2, .y = 1}).topTexture = 254;
    CHECK(MakeGroundParts(heights, cover.View()).has_value());

    // Without any texture, no cell can be drawn.
    cover = whole;
    cover.steps.clear();
    CheckRefused(heights, cover, "the cell (0, 0) has the texture 0, and there are 0 textures");
}
