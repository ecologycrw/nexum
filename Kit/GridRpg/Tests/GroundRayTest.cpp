// Where a ray meets the ground (CA-15 of slice 10): the hard cases, one by one, with the points worked out by
// hand, and the comparison with another search, written here from the description in the plan of the slice
// ("A célula sob o mouse"), which tests every triangle of the map. The numbers are of the tests alone
// (GroundMaps.hpp).
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace {

using ground_test::GridOf;
using ground_test::kSide;
using ground_test::kSpecial;
using ground_test::LevelMap;
using ground_test::Map;
using ground_test::MapOf;
using nexum::core::DVec3;
using nexum::gridrpg::FindGround;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundHit;
using nexum::gridrpg::GroundRay;
using nexum::gridrpg::HeightGrid;

// Much less than anything that the tests tell apart, and much more than the rounding.
constexpr double kClose = 1e-6;

[[nodiscard]] bool AreClose(const DVec3& first, const DVec3& second) {
    return nexum::core::Length(first - second) < kClose;
}

void CheckHit(const std::optional<GroundHit>& hit, GridCell cell, const DVec3& point) {
    REQUIRE(hit.has_value());
    CHECK(hit->cell.x == cell.x);
    CHECK(hit->cell.y == cell.y);
    CAPTURE(hit->point.x);
    CAPTURE(hit->point.y);
    CAPTURE(hit->point.z);
    CHECK(AreClose(hit->point, point));
}

// One triangle of the ground, with its corners against the clock seen from above.
struct Triangle {
    GridCell cell;
    std::array<DVec3, 3> corners;
};

// The triangles of the whole map, straight from its heights: neither the grid nor the search of the kit is
// asked.
[[nodiscard]] std::vector<Triangle> EveryTriangle(const Map& map) {
    std::vector<Triangle> triangles;
    const auto cornerAt = [&map](std::int32_t x, std::int32_t y) {
        const std::size_t place =
            (static_cast<std::size_t>(y) * map.size.columns) + static_cast<std::size_t>(x);
        const bool isSpecial = (map.attributes[place] & (ground_test::kOneBit | ground_test::kOtherBit)) != 0;
        return DVec3{x * double{kSide}, y * double{kSide}, isSpecial ? kSpecial : map.heights[place]};
    };
    for (std::int32_t y = 0; y + 1 < map.size.rows; ++y) {
        for (std::int32_t x = 0; x + 1 < map.size.columns; ++x) {
            const DVec3 first = cornerAt(x, y);
            const DVec3 across = cornerAt(x + 1, y + 1);
            triangles.push_back({.cell = {.x = x, .y = y}, .corners = {first, cornerAt(x + 1, y), across}});
            triangles.push_back({.cell = {.x = x, .y = y}, .corners = {first, across, cornerAt(x, y + 1)}});
        }
    }
    return triangles;
}

// What the search does with a point on an edge of a triangle.
enum class Edges : std::uint8_t {
    Count,
    // As in the search that the plan describes, where only a point strictly inside a triangle counts.
    DoNotCount,
};

[[nodiscard]] bool IsInside(const Triangle& triangle, const DVec3& point, Edges edges) {
    for (std::size_t index = 0; index < triangle.corners.size(); ++index) {
        const DVec3 from = triangle.corners.at(index);
        const DVec3 side = triangle.corners.at((index + 1) % triangle.corners.size()) - from;
        // Above 0 on the inner side of this edge, seen from above.
        const double inner = (side.x * (point.y - from.y)) - (side.y * (point.x - from.x));
        if (edges == Edges::Count ? inner < -1e-9 : inner <= 0.0) {
            return false;
        }
    }
    return true;
}

// The nearest hit among all the triangles, by the plane of each one.
[[nodiscard]] std::optional<GroundHit> SearchEveryTriangle(const std::vector<Triangle>& triangles,
                                                           const GroundRay& ray, Edges edges) {
    const DVec3 way = ray.end - ray.start;
    std::optional<GroundHit> nearest;
    double nearestPart = std::numeric_limits<double>::infinity();
    for (const Triangle& triangle : triangles) {
        const auto& [a, b, c] = triangle.corners;
        const DVec3 up = nexum::core::Cross(b - a, c - a);
        const double towards = nexum::core::Dot(up, way);
        if (towards >= 0.0) {
            continue;
        }
        const double part = nexum::core::Dot(up, a - ray.start) / towards;
        const DVec3 point = ray.start + (way * part);
        if (part >= 0.0 && part <= 1.0 && part < nearestPart && IsInside(triangle, point, edges)) {
            nearest = GroundHit{.cell = triangle.cell, .point = point};
            nearestPart = part;
        }
    }
    return nearest;
}

// Whether a point of the map is under the ground, by more than the rounding.
[[nodiscard]] bool GoesUnder(const std::vector<Triangle>& triangles, const DVec3& point) {
    const GroundRay fall{.start = {point.x, point.y, 500.0}, .end = {point.x, point.y, point.z + kClose}};
    return SearchEveryTriangle(triangles, fall, Edges::Count).has_value();
}

// Whether the ray, at a point of the ground, comes from above it and goes under it.
[[nodiscard]] bool GoesDownAt(const std::vector<Triangle>& triangles, const GroundRay& ray,
                              const DVec3& point) {
    const DVec3 step = (ray.end - ray.start) * 1e-3;
    return !GoesUnder(triangles, point - step) && GoesUnder(triangles, point + step);
}

// Whether a point of the ground is on the edge of the map.
[[nodiscard]] bool IsOnMapEdge(const DVec3& point, GridSize size) {
    const double farX = (size.columns - 1) * double{kSide};
    const double farY = (size.rows - 1) * double{kSide};
    return point.x < kClose || point.y < kClose || point.x > farX - kClose || point.y > farY - kClose;
}

// Numbers at random that are the same in every system: the draws of the standard library are, and its
// distributions are not.
class Draws {
public:
    explicit Draws(std::uint32_t seed) : m_random(seed) {}

    // A whole number from the least to the greatest, both included.
    [[nodiscard]] std::int32_t Whole(std::int32_t least, std::int32_t greatest) {
        const auto choices = static_cast<std::uint32_t>(greatest - least + 1);
        return least + static_cast<std::int32_t>(m_random() % choices);
    }

    [[nodiscard]] double Between(double least, double greatest) {
        return least + ((greatest - least) * (static_cast<double>(m_random()) / 4294967296.0));
    }

    [[nodiscard]] bool OneIn(std::int32_t times) { return Whole(1, times) == 1; }

private:
    std::mt19937 m_random;
};

// A map at random, of one of three kinds: every corner on its own, steps between two levels, and low hills.
// One cell in eight is special in half of the maps.
[[nodiscard]] Map DrawMap(Draws& draws) {
    const GridSize size{.columns = static_cast<std::uint16_t>(draws.Whole(3, 14)),
                        .rows = static_cast<std::uint16_t>(draws.Whole(3, 14))};
    Map map = LevelMap(size);
    const std::int32_t kind = draws.Whole(0, 2);
    const bool hasSpecial = draws.OneIn(2);
    for (std::size_t place = 0; place < size.CellCount(); ++place) {
        const std::array<std::int32_t, 3> heights{draws.Whole(-20, 60), draws.OneIn(3) ? 48 : 0,
                                                  draws.Whole(0, 4)};
        map.heights.at(place) = static_cast<float>(heights.at(static_cast<std::size_t>(kind)));
        if (hasSpecial && draws.OneIn(8)) {
            map.attributes.at(place) = ground_test::kOneBit;
        }
    }
    return map;
}

// A point in the map or around it, under the ground or above it.
[[nodiscard]] DVec3 DrawPoint(Draws& draws, GridSize size) {
    const double lengthX = size.columns * double{kSide};
    const double lengthY = size.rows * double{kSide};
    return {draws.Between(-0.5 * lengthX, 1.5 * lengthX), draws.Between(-0.5 * lengthY, 1.5 * lengthY),
            draws.Between(-40.0, 120.0)};
}

// A ray at random. Some of them are vertical, level, or along a side or a diagonal of the cells.
[[nodiscard]] GroundRay DrawRay(Draws& draws, GridSize size) {
    GroundRay ray{.start = DrawPoint(draws, size), .end = DrawPoint(draws, size)};
    if (!draws.OneIn(4)) {
        // From above, down to a point of the map under the ground, as the one of the mouse.
        ray.start.z = draws.Between(20.0, 160.0);
        ray.end = {draws.Between(0.0, size.columns * double{kSide}),
                   draws.Between(0.0, size.rows * double{kSide}), draws.Between(-60.0, 20.0)};
    }
    switch (draws.Whole(0, 9)) {
    case 0:
        ray.end.x = ray.start.x;
        break;
    case 1:
        ray.end.y = ray.start.y;
        break;
    case 2:
        ray.end.x = ray.start.x;
        ray.end.y = ray.start.y;
        break;
    case 3:
        ray.end.z = ray.start.z;
        break;
    case 4:
        ray.end.y = ray.start.y + (ray.end.x - ray.start.x);
        break;
    default:
        break;
    }
    return ray;
}

// A ray that comes from above and goes through the target, of whole numbers or of any numbers.
[[nodiscard]] GroundRay DrawRayThrough(Draws& draws, const DVec3& target) {
    if (draws.OneIn(2)) {
        const DVec3 away{draws.Whole(-24, 24), draws.Whole(-24, 24), draws.Whole(16, 90)};
        return {.start = target + away, .end = target - away};
    }
    const DVec3 away{draws.Between(-24.0, 24.0), draws.Between(-24.0, 24.0), draws.Between(16.0, 90.0)};
    return {.start = target + away, .end = target - (away * draws.Between(0.5, 4.0))};
}

// A point on an edge of a cell: a part of the way from its first corner to another corner of one of its two
// triangles, in the order of EveryTriangle.
struct EdgePoint {
    std::string_view name;
    std::size_t triangle = 0;
    std::size_t corner = 0;
    double part = 0.0;
};

constexpr std::array<EdgePoint, 4> kEdgePoints{
    {{.name = "a corner"},
     {.name = "an edge along x", .corner = 1, .part = 0.25},
     {.name = "the diagonal", .corner = 2, .part = 0.5},
     {.name = "an edge along y", .triangle = 1, .corner = 2, .part = 0.75}}};

[[nodiscard]] DVec3 PointOn(const EdgePoint& edge, const std::vector<Triangle>& triangles, GridSize size,
                            GridCell cell) {
    const std::int32_t place = (cell.y * (size.columns - 1)) + cell.x;
    const auto& corners = triangles.at((static_cast<std::size_t>(place) * 2) + edge.triangle).corners;
    return corners[0] + ((corners.at(edge.corner) - corners[0]) * edge.part);
}

// Level at 0 but for a hill across the way along x: it goes up in the cells x = 2, is level at 32 in x = 3
// and goes down in x = 4.
[[nodiscard]] Map HillMap() {
    return MapOf({.columns = 7, .rows = 2}, {0, 0, 0, 32, 32, 0, 0, 0, 0, 0, 32, 32, 0, 0});
}

} // namespace

TEST_CASE("[0010-CA-15] a ray finds the same cell and point as a search through every triangle") {
    constexpr std::uint32_t kMaps = 120;
    constexpr int kRaysPerMap = 250;
    int hits = 0;
    int misses = 0;
    int hiding = 0;
    for (std::uint32_t seed = 1; seed <= kMaps; ++seed) {
        CAPTURE(seed);
        Draws draws(seed);
        const Map map = DrawMap(draws);
        const HeightGrid grid = GridOf(map);
        const std::vector<Triangle> triangles = EveryTriangle(map);
        for (int number = 0; number < kRaysPerMap; ++number) {
            CAPTURE(number);
            const GroundRay ray = DrawRay(draws, map.size);
            const std::optional<GroundHit> expected = SearchEveryTriangle(triangles, ray, Edges::Count);
            const std::optional<GroundHit> found = FindGround(grid, ray);
            REQUIRE(found.has_value() == expected.has_value());
            if (!expected) {
                ++misses;
                continue;
            }
            ++hits;
            CheckHit(found, expected->cell, expected->point);
            // Whether the ray would meet the ground again, farther away.
            const GroundRay rest{.start = expected->point + ((ray.end - ray.start) * 1e-6), .end = ray.end};
            if (SearchEveryTriangle(triangles, rest, Edges::Count)) {
                ++hiding;
            }
        }
    }
    // The rays put the search to the test: many of them hit, many miss, and many hit a place that hides
    // another one.
    CHECK(hits + misses == static_cast<int>(kMaps) * kRaysPerMap);
    CAPTURE(hits);
    CAPTURE(misses);
    CAPTURE(hiding);
    CHECK(hits > 10'000);
    CHECK(misses > 5'000);
    CHECK(hiding > 1'000);
}

TEST_CASE("[0010-CA-15] no ray that goes down into the ground passes between two triangles") {
    // Each ray goes through a point on an edge between two triangles, and may meet the ground before it. Half
    // of the rays have whole numbers, and pass exactly there. The others have any number, and pass as near as
    // the rounding lets them, on one side of the edge or on the other.
    constexpr std::uint32_t kMaps = 100;
    constexpr int kRaysPerMap = 80;
    int there = 0;
    int before = 0;
    int undecided = 0;
    int lostByTheOther = 0;
    for (std::uint32_t seed = 1; seed <= kMaps; ++seed) {
        CAPTURE(seed);
        Draws draws(seed);
        const Map map = DrawMap(draws);
        const HeightGrid grid = GridOf(map);
        const std::vector<Triangle> triangles = EveryTriangle(map);
        for (int number = 0; number < kRaysPerMap; ++number) {
            CAPTURE(number);
            const EdgePoint& edge = kEdgePoints.at(static_cast<std::size_t>(draws.Whole(0, 3)));
            const GridCell cell{.x = draws.Whole(1, map.size.columns - 2),
                                .y = draws.Whole(1, map.size.rows - 2)};
            CAPTURE(edge.name);
            CAPTURE(cell.x);
            CAPTURE(cell.y);
            const DVec3 target = PointOn(edge, triangles, map.size, cell);
            const GroundRay ray = DrawRayThrough(draws, target);
            if (!GoesDownAt(triangles, ray, target)) {
                // It comes out of the ground there, or only touches it, from above or from under it.
                continue;
            }
            const std::optional<GroundHit> found = FindGround(grid, ray);
            REQUIRE(found.has_value());
            const std::optional<GroundHit> expected = SearchEveryTriangle(triangles, ray, Edges::Count);
            REQUIRE(expected.has_value());
            if (!AreClose(found->point, expected->point)) {
                // The rounding decides where there is nothing to pass between: whether each search counts a
                // crest that the ray only touches, and a point exactly on the edge of the map, and where it
                // goes into a triangle when it is on its way along it, exactly on the ground.
                const DVec3 first = found->point.z > expected->point.z ? found->point : expected->point;
                CHECK((IsOnMapEdge(first, map.size) || !GoesDownAt(triangles, ray, first)));
                ++undecided;
            }
            if (!AreClose(found->point, target)) {
                ++before;
                continue;
            }
            ++there;
            const std::optional<GroundHit> strict = SearchEveryTriangle(triangles, ray, Edges::DoNotCount);
            if (!strict || !AreClose(strict->point, target)) {
                ++lostByTheOther;
            }
        }
    }
    CAPTURE(there);
    CAPTURE(before);
    CAPTURE(undecided);
    CAPTURE(lostByTheOther);
    CHECK(there > 4'000);
    CHECK(before > 300);
    CHECK(undecided < 20);
    // The search that only takes a point inside a triangle loses many of these points.
    CHECK(lostByTheOther > 2'000);
}

TEST_CASE("[0010-CA-15] a point exactly on an edge or on a corner of a triangle counts") {
    const Map map = LevelMap({.columns = 5, .rows = 5}, 4.0F);
    const HeightGrid grid = GridOf(map);
    const std::vector<Triangle> triangles = EveryTriangle(map);
    const GridCell cell{.x = 2, .y = 1};
    for (const EdgePoint& edge : kEdgePoints) {
        CAPTURE(edge.name);
        const DVec3 target = PointOn(edge, triangles, map.size, cell);
        // From one side, along the edges and the diagonal, and from right above.
        for (const DVec3& away : {DVec3{12.0, 20.0, 32.0}, DVec3{8.0, 0.0, 16.0}, DVec3{0.0, 8.0, 16.0},
                                  DVec3{-8.0, -8.0, 16.0}, DVec3{0.0, 0.0, 16.0}}) {
            CAPTURE(away.x);
            CAPTURE(away.y);
            const GroundRay ray{.start = target + away, .end = target - away};
            // The search that the plan describes has nothing here: it is the only difference, on purpose.
            CHECK_FALSE(SearchEveryTriangle(triangles, ray, Edges::DoNotCount).has_value());
            const std::optional<GroundHit> hit = FindGround(grid, ray);
            REQUIRE(hit.has_value());
            CHECK(AreClose(hit->point, target));
            // The rounding puts the point on one side of the edge or on the other, and the cell is the same.
            CHECK(hit->cell.x == static_cast<std::int32_t>(std::floor(hit->point.x / kSide)));
            CHECK(hit->cell.y == static_cast<std::int32_t>(std::floor(hit->point.y / kSide)));
        }
    }
}

TEST_CASE("[0010-CA-15] a vertical ray meets the ground only on its way down") {
    // The heights of the twisted cell are 16, 48, 80 and 32.
    const HeightGrid grid = GridOf(MapOf({.columns = 2, .rows = 2}, {16, 48, 80, 32}));
    const auto fall = [&grid](double x, double y) {
        return FindGround(grid, {.start = {x, y, 200.0}, .end = {x, y, -200.0}});
    };
    // The middle of the diagonal, and one point on each side of it.
    CheckHit(fall(4.0, 4.0), {}, {4.0, 4.0, 24.0});
    CheckHit(fall(4.0, 2.0), {}, {4.0, 2.0, 28.0});
    CheckHit(fall(2.0, 4.0), {}, {2.0, 4.0, 36.0});
    // The edge of the ground still has ground, and its cell is the one before it.
    CheckHit(fall(8.0, 8.0), {}, {8.0, 8.0, 32.0});
    CheckHit(fall(0.0, 0.0), {}, {0.0, 0.0, 16.0});
    CHECK_FALSE(fall(8.001, 4.0).has_value());
    CHECK_FALSE(fall(-0.001, 4.0).has_value());
    CHECK_FALSE(FindGround(grid, {.start = {4.0, 2.0, -200.0}, .end = {4.0, 2.0, 200.0}}).has_value());
}

TEST_CASE("[0010-CA-15] a ray along the ground does not go down into it, until the ground goes up") {
    const HeightGrid level = GridOf(LevelMap({.columns = 7, .rows = 2}));
    const HeightGrid hill = GridOf(HillMap());
    // Sixteen cells long, so the ray gets to the edge of each cell with exact numbers.
    const auto along = [](double height) {
        return GroundRay{.start = {-8.0, 4.0, height}, .end = {120.0, 4.0, height}};
    };
    for (const double height : {-1.0, 0.0, 1.0}) {
        CAPTURE(height);
        CHECK_FALSE(FindGround(level, along(height)).has_value());
    }
    // Above the hill, over its top, into its side, and exactly on the ground before it.
    CHECK_FALSE(FindGround(hill, along(33.0)).has_value());
    CheckHit(FindGround(hill, along(32.0)), {.x = 3, .y = 0}, {24.0, 4.0, 32.0});
    CheckHit(FindGround(hill, along(8.0)), {.x = 2, .y = 0}, {18.0, 4.0, 8.0});
    CheckHit(FindGround(hill, along(0.0)), {.x = 2, .y = 0}, {16.0, 4.0, 0.0});
}

TEST_CASE("[0010-CA-15] a step of the ground hides the cell behind it") {
    const HeightGrid level = GridOf(LevelMap({.columns = 7, .rows = 2}));
    const HeightGrid hill = GridOf(HillMap());
    const GridCell behind{.x = 5, .y = 0};
    // Without the hill, the ray gets to the cell behind it. With the hill, it stops on its side.
    const GroundRay low{.start = {0.0, 4.0, 44.0}, .end = {48.0, 4.0, -4.0}};
    CheckHit(FindGround(level, low), behind, {44.0, 4.0, 0.0});
    CheckHit(FindGround(hill, low), {.x = 2, .y = 0}, {21.6, 4.0, 22.4});
    // On its top.
    const GroundRay middle{.start = {0.0, 4.0, 84.0}, .end = {48.0, 4.0, -12.0}};
    CheckHit(FindGround(level, middle), behind, {42.0, 4.0, 0.0});
    CheckHit(FindGround(hill, middle), {.x = 3, .y = 0}, {26.0, 4.0, 32.0});
    // And a steep one passes over the hill.
    const GroundRay steep{.start = {24.0, 4.0, 72.0}, .end = {49.0, 4.0, -18.0}};
    CheckHit(FindGround(level, steep), behind, {44.0, 4.0, 0.0});
    CheckHit(FindGround(hill, steep), behind, {44.0, 4.0, 0.0});
}

TEST_CASE("[0010-CA-15] a ray may start inside the map, on the ground or under it") {
    const HeightGrid hill = GridOf(HillMap());
    // Above the first cell.
    CheckHit(FindGround(hill, {.start = {4.0, 4.0, 2.0}, .end = {8.0, 4.0, -2.0}}), {.x = 0, .y = 0},
             {6.0, 4.0, 0.0});
    // On the ground, on its way down: there.
    CheckHit(FindGround(hill, {.start = {4.0, 4.0, 0.0}, .end = {4.0, 4.0, -8.0}}), {.x = 0, .y = 0},
             {4.0, 4.0, 0.0});
    // Under the hill: it comes out on the other side, which does not count, and goes on to the ground behind.
    CheckHit(FindGround(hill, {.start = {28.0, 4.0, 16.0}, .end = {60.0, 4.0, -16.0}}), {.x = 5, .y = 0},
             {44.0, 4.0, 0.0});
    // Under the ground, and never out of it.
    CHECK_FALSE(FindGround(hill, {.start = {4.0, 4.0, -1.0}, .end = {4.0, 4.0, -9.0}}).has_value());
}

TEST_CASE("[0010-CA-15] a ray that comes from outside meets the ground only over the map") {
    const HeightGrid level = GridOf(LevelMap({.columns = 5, .rows = 4}));
    // From each side, into the cell (1, 1), at (12, 12).
    for (const DVec3& away : {DVec3{40.0, 0.0, 10.0}, DVec3{-40.0, 0.0, 10.0}, DVec3{0.0, 40.0, 10.0},
                              DVec3{0.0, -40.0, 10.0}, DVec3{-40.0, 30.0, 10.0}}) {
        CAPTURE(away.x);
        CAPTURE(away.y);
        const DVec3 target{12.0, 12.0, 0.0};
        CheckHit(FindGround(level, {.start = target + away, .end = target - away}), {.x = 1, .y = 1}, target);
        // Not when it ends before the ground, and also when it ends exactly on it.
        CHECK_FALSE(FindGround(level, {.start = target + away, .end = target + (away * 0.125)}).has_value());
        CheckHit(FindGround(level, {.start = target + away, .end = target}), {.x = 1, .y = 1}, target);
        // Nor in the other direction.
        CHECK_FALSE(FindGround(level, {.start = target + away, .end = target + (away * 2.0)}).has_value());
    }
    // It gets to the height of the ground before the map, after it, and beside it.
    CHECK_FALSE(FindGround(level, {.start = {-40.0, 12.0, 10.0}, .end = {60.0, 12.0, -90.0}}).has_value());
    CHECK_FALSE(FindGround(level, {.start = {-10.0, 12.0, 90.0}, .end = {90.0, 12.0, -10.0}}).has_value());
    CHECK_FALSE(FindGround(level, {.start = {-10.0, -12.0, 40.0}, .end = {30.0, -12.0, -40.0}}).has_value());
    // The last column and the last row of the grid have no ground: it ends at x = 32 and at y = 24.
    CheckHit(FindGround(level, {.start = {31.0, 23.0, 9.0}, .end = {31.0, 23.0, -9.0}}), {.x = 3, .y = 2},
             {31.0, 23.0, 0.0});
    CHECK_FALSE(FindGround(level, {.start = {33.0, 12.0, 9.0}, .end = {33.0, 12.0, -9.0}}).has_value());
    CHECK_FALSE(FindGround(level, {.start = {12.0, 25.0, 9.0}, .end = {12.0, 25.0, -9.0}}).has_value());
}

TEST_CASE("[0010-CA-15] a ray meets the ground that is drawn, with the special height at a corner") {
    // Level at 0, with the cell (2, 1) special: its corner stands out in the four cells around it.
    Map map = LevelMap({.columns = 5, .rows = 4});
    map.attributes.at(7) = ground_test::kOtherBit;
    const HeightGrid grid = GridOf(map);
    // In the cell (1, 0), whose corner across is that one, a quarter of the way up.
    CheckHit(FindGround(grid, {.start = {12.0, 2.0, 90.0}, .end = {12.0, 2.0, -90.0}}), {.x = 1, .y = 0},
             {12.0, 2.0, 10.0});
    CHECK(grid.HeightAt({12.0F, 2.0F}) == 0.0F);
    // In the special cell, where whoever stands is at the special height, three quarters of the way down.
    CheckHit(FindGround(grid, {.start = {22.0, 12.0, 90.0}, .end = {22.0, 12.0, -90.0}}), {.x = 2, .y = 1},
             {22.0, 12.0, 10.0});
    CHECK(grid.HeightAt({22.0F, 12.0F}) == kSpecial);
}

TEST_CASE("[0010-CA-15] a ray goes through as many cells as there are on its way") {
    // Down to the middle of the last cell of a long map, over all the others.
    constexpr GridSize kLong{.columns = 900, .rows = 2};
    const double farX = (kLong.columns - 1.5) * kSide;
    CheckHit(FindGround(GridOf(LevelMap(kLong)), {.start = {0.0, 4.0, 1.0}, .end = {farX, 4.0, 0.0}}),
             {.x = kLong.columns - 2, .y = 0}, {farX, 4.0, 0.0});
    // And across a square one, over two cells of each row and of each column: no straight line has more.
    constexpr GridSize kSquare{.columns = 60, .rows = 60};
    const double away = 57.0 * kSide;
    const HeightGrid square = GridOf(LevelMap(kSquare));
    for (const double height : {1.0, 1e-3}) {
        CAPTURE(height);
        CheckHit(FindGround(square, {.start = {2.0, 6.0, height}, .end = {away + 10.0, away + 14.0, 0.0}}),
                 {.x = 58, .y = 58}, {away + 10.0, away + 14.0, 0.0});
    }
}

TEST_CASE("[0010-CA-15] a ray with a number that is not finite meets nothing") {
    const HeightGrid grid = GridOf(LevelMap({.columns = 5, .rows = 5}));
    const GroundRay ray{.start = {12.0, 12.0, 8.0}, .end = {12.0, 12.0, -8.0}};
    CheckHit(FindGround(grid, ray), {.x = 1, .y = 1}, {12.0, 12.0, 0.0});
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    for (const double wrong : {std::numeric_limits<double>::quiet_NaN(), kInfinity, -kInfinity}) {
        CAPTURE(wrong);
        for (const auto axis : {&DVec3::x, &DVec3::y, &DVec3::z}) {
            GroundRay wrongStart = ray;
            wrongStart.start.*axis = wrong;
            CHECK_FALSE(FindGround(grid, wrongStart).has_value());
            GroundRay wrongEnd = ray;
            wrongEnd.end.*axis = wrong;
            CHECK_FALSE(FindGround(grid, wrongEnd).has_value());
        }
    }
}

TEST_CASE("[0010-CA-15] a ray of any length ends, and its hit is on the map") {
    const HeightGrid grid = GridOf(LevelMap({.columns = 5, .rows = 5}));
    constexpr double kLargest = std::numeric_limits<double>::max();
    // Too long to have a length.
    CHECK_FALSE(
        FindGround(grid, {.start = {12.0, 12.0, kLargest}, .end = {12.0, 12.0, -kLargest}}).has_value());
    // The largest that has one, and a side so small that the ray has too many cells to count.
    CheckHit(FindGround(grid, {.start = {12.0, 12.0, kLargest / 4}, .end = {12.0, 12.0, -kLargest / 4}}),
             {.x = 1, .y = 1}, {12.0, 12.0, 0.0});
    nexum::gridrpg::HeightRules tiny = ground_test::kRules;
    tiny.cellSide = std::numeric_limits<float>::min();
    CHECK_FALSE(FindGround(GridOf(LevelMap({.columns = 5, .rows = 5}), tiny),
                           {.start = {-kLargest / 4, 0.0, 1.0}, .end = {kLargest / 4, 0.0, -1.0}})
                    .has_value());
    // Along the ground, from very far and with very small steps. Where they pass is lost in the rounding, and
    // the hit, if there is one, is still a cell of the map.
    constexpr double kSmallest = std::numeric_limits<double>::denorm_min();
    for (const double far : {1e6, 1e15, 1e30, 1e300}) {
        CAPTURE(far);
        for (const double beside : {-far, -1.0, -kSmallest, 0.0, kSmallest, 1.0, far}) {
            CAPTURE(beside);
            const auto hit = FindGround(
                grid, {.start = {12.0 - far, 12.0 - beside, far}, .end = {12.0 + far, 12.0 + beside, -far}});
            if (hit) {
                CHECK(grid.GroundOf(hit->cell).has_value());
            }
        }
    }
}

TEST_CASE("[0010-CA-15] a map without a whole cell has no ground") {
    const GroundRay ray{.start = {1.0, 1.0, 9.0}, .end = {1.0, 1.0, -9.0}};
    for (const GridSize size : {GridSize{.columns = 0, .rows = 0}, GridSize{.columns = 0, .rows = 3},
                                GridSize{.columns = 1, .rows = 3}, GridSize{.columns = 3, .rows = 1}}) {
        CAPTURE(size.columns);
        CAPTURE(size.rows);
        CHECK_FALSE(FindGround(GridOf(LevelMap(size)), ray).has_value());
    }
    CHECK(FindGround(GridOf(LevelMap({.columns = 2, .rows = 2})), ray).has_value());
}
