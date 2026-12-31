// Whether a camera may see what is in a box (CA-18 of slice 10): the hard places, one by one, with the edges
// worked out by hand, and the parts of a whole ground against another way to tell what is seen, written here:
// it cuts each triangle by the edges of the image and looks for what is left. The numbers are of the tests
// alone (GroundMaps.hpp).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"

namespace {

using ground_test::GridOf;
using ground_test::kOneBit;
using ground_test::kSide;
using ground_test::LevelMap;
using ground_test::Map;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::AerialCameraRules;
using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundCorner;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::ImageSize;
using nexum::gridrpg::MakeGroundParts;
using nexum::gridrpg::ViewVolume;
using nexum::gridrpg::WorldBox;

constexpr DVec3 kNorth{0.0, 1.0, 0.0};

// A camera that looks straight down from z = 100 and sees, without perspective, x from -40 to 40, y from -30
// to 30 and z from 90, 10 ahead of it, down to -10.
[[nodiscard]] DMat4 FromAbove() {
    return nexum::core::Orthographic(-40.0, 40.0, -30.0, 30.0, 10.0, 110.0) *
           nexum::core::LookAt(DVec3{0.0, 0.0, 100.0}, DVec3{0.0, 0.0, 0.0}, kNorth);
}

// A camera at the origin that looks to the north, with Z up, a quarter of a turn wide and as tall: at a
// distance d ahead, it sees d to each side. From 2 to 50 ahead.
[[nodiscard]] DMat4 ToTheNorth() {
    const double quarterTurn = std::atan(1.0) * 2.0;
    return nexum::core::Perspective(quarterTurn, 1.0, 2.0, 50.0) *
           nexum::core::LookAt(DVec3{0.0, 0.0, 0.0}, kNorth, DVec3{0.0, 0.0, 1.0});
}

// --- The other way to tell what is seen ------------------------------------------------------------------

// A point in the clip space of the image, before the division by w.
struct ClipPoint {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 0.0;
};

// How far a point is to the inner side of one of the six edges.
[[nodiscard]] double InsideOf(const ClipPoint& point, int edge) {
    const std::array<double, 6> distances{point.w + point.x, point.w - point.x, point.w + point.y,
                                          point.w - point.y, point.z,           point.w - point.z};
    return distances.at(static_cast<std::size_t>(edge));
}

// A triangle, or what is left of it: each of the six cuts adds at most one corner.
struct Polygon {
    std::array<ClipPoint, 9> corners{};
    std::size_t count = 0;

    void Add(const ClipPoint& corner) { corners.at(count++) = corner; }
};

// What is left of a polygon after what is outside an edge is cut off.
[[nodiscard]] Polygon CutBy(const Polygon& polygon, int edge) {
    Polygon left;
    for (std::size_t place = 0; place < polygon.count; ++place) {
        const ClipPoint& from = polygon.corners.at(place);
        const ClipPoint& to = polygon.corners.at((place + 1) % polygon.count);
        const double fromInside = InsideOf(from, edge);
        const double toInside = InsideOf(to, edge);
        if (fromInside >= 0.0) {
            left.Add(from);
        }
        if ((fromInside >= 0.0) != (toInside >= 0.0)) {
            const double part = fromInside / (fromInside - toInside);
            left.Add({.x = from.x + ((to.x - from.x) * part),
                      .y = from.y + ((to.y - from.y) * part),
                      .z = from.z + ((to.z - from.z) * part),
                      .w = from.w + ((to.w - from.w) * part)});
        }
    }
    return left;
}

[[nodiscard]] ClipPoint PlaceOf(const DMat4& viewProjection, const Vec3& point) {
    const auto rowAt = [&](int row) {
        return (viewProjection[0][row] * point.x) + (viewProjection[1][row] * point.y) +
               (viewProjection[2][row] * point.z) + viewProjection[3][row];
    };
    return {.x = rowAt(0), .y = rowAt(1), .z = rowAt(2), .w = rowAt(3)};
}

// Whether any piece of a triangle is inside the image.
[[nodiscard]] bool IsSeen(const DMat4& viewProjection, const Vec3& first, const Vec3& second,
                          const Vec3& third) {
    Polygon left;
    for (const Vec3& corner : {first, second, third}) {
        left.Add(PlaceOf(viewProjection, corner));
    }
    for (int edge = 0; edge < 6 && left.count > 0; ++edge) {
        left = CutBy(left, edge);
    }
    return left.count > 0;
}

// Whether any piece of a part is, by all of its triangles.
[[nodiscard]] bool IsSeen(const DMat4& viewProjection, const GroundPart& part) {
    for (std::size_t cell = 0; cell < part.corners.size(); cell += 4) {
        const GroundCorner* const corners = &part.corners[cell];
        if (IsSeen(viewProjection, corners[0].position, corners[1].position, corners[2].position) ||
            IsSeen(viewProjection, corners[0].position, corners[2].position, corners[3].position)) {
            return true;
        }
    }
    return false;
}

// --- The grounds and the cameras of the comparison -------------------------------------------------------

[[nodiscard]] std::vector<GroundPart> PartsOf(const HeightGrid& heights) {
    const std::vector<CellSurface> surfaces(heights.Size().CellCount(), CellSurface{.hasGround = true});
    const std::vector<std::uint8_t> alphas(surfaces.size());
    const std::array steps{Vec2{1.0F, 1.0F}};
    auto parts = MakeGroundParts(heights, {.surfaces = surfaces, .topAlphas = alphas, .textureSteps = steps});
    REQUIRE_MESSAGE(parts.has_value(), (parts ? "" : parts.error().message));
    return *std::move(parts);
}

// Hills everywhere, and here and there a cell of the special height, far above them.
[[nodiscard]] HeightGrid Hills(GridSize size, std::mt19937& random) {
    Map map = LevelMap(size);
    for (float& height : map.heights) {
        height = static_cast<float>(random() % 25);
    }
    for (std::uint8_t& attribute : map.attributes) {
        attribute = random() % 200 == 0 ? kOneBit : std::uint8_t{0};
    }
    return GridOf(map);
}

// How many parts each camera saw, by the two ways.
struct Counts {
    std::size_t cameras = 0;
    std::size_t parts = 0;
    std::size_t kept = 0;
    std::size_t seen = 0;
    std::size_t lost = 0;
};

void Compare(Counts& counts, const std::vector<GroundPart>& parts, const AerialCamera& camera,
             ImageSize image) {
    const DMat4 viewProjection = camera.Projection(image) * camera.View();
    const ViewVolume volume(viewProjection);
    ++counts.cameras;
    for (const GroundPart& part : parts) {
        const bool isKept = volume.MaySee(part.box);
        const bool isSeen = IsSeen(viewProjection, part);
        ++counts.parts;
        counts.kept += isKept ? 1U : 0U;
        counts.seen += isSeen ? 1U : 0U;
        counts.lost += isSeen && !isKept ? 1U : 0U;
    }
}

} // namespace

TEST_CASE("[0010-CA-18] a box is out of an image without perspective when it is past one of its six sides, "
          "and not when it touches one") {
    const ViewVolume volume(FromAbove());
    struct Example {
        const char* side;
        // Which of x, y and z, where the side is, and to where it is outside.
        int axis;
        float edge;
        float outward;
    };
    constexpr std::array<Example, 6> kSides{{{"left", 0, -40.0F, -1.0F},
                                             {"right", 0, 40.0F, 1.0F},
                                             {"bottom", 1, -30.0F, -1.0F},
                                             {"top", 1, 30.0F, 1.0F},
                                             {"near", 2, 90.0F, 1.0F},
                                             {"far", 2, -10.0F, -1.0F}}};
    for (const Example& example : kSides) {
        CAPTURE(example.side);
        // A box of 1 at the middle of the image but for one axis, where it starts so far past the side.
        const auto boxFrom = [&example](float past) {
            WorldBox box{.least = {-0.5F, -0.5F, 40.0F}, .most = {0.5F, 0.5F, 41.0F}};
            const float start = example.edge + (past * example.outward);
            const float end = start + example.outward;
            box.least[example.axis] = std::min(start, end);
            box.most[example.axis] = std::max(start, end);
            return box;
        };
        CHECK(volume.MaySee(boxFrom(-0.5F)));
        CHECK(volume.MaySee(boxFrom(0.0F)));
        CHECK_FALSE(volume.MaySee(boxFrom(0.01F)));
        CHECK_FALSE(volume.MaySee(boxFrom(1'000.0F)));
    }
}

TEST_CASE("[0010-CA-18] with perspective, a box beside, above, behind or beyond what is seen is out") {
    const ViewVolume volume(ToTheNorth());
    // 20 ahead, the image goes 20 to each side: the box touches it with its far corner only.
    CHECK(volume.MaySee({.least = {20.0F, 10.0F, -1.0F}, .most = {30.0F, 20.0F, 1.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {20.1F, 10.0F, -1.0F}, .most = {30.0F, 20.0F, 1.0F}}));
    CHECK(volume.MaySee({.least = {-30.0F, 10.0F, -1.0F}, .most = {-20.0F, 20.0F, 1.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {-30.0F, 10.0F, -1.0F}, .most = {-20.1F, 20.0F, 1.0F}}));
    CHECK(volume.MaySee({.least = {-1.0F, 10.0F, 20.0F}, .most = {1.0F, 20.0F, 25.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {-1.0F, 10.0F, 20.1F}, .most = {1.0F, 20.0F, 25.0F}}));
    CHECK(volume.MaySee({.least = {-1.0F, 10.0F, -25.0F}, .most = {1.0F, 20.0F, -20.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {-1.0F, 10.0F, -25.0F}, .most = {1.0F, 20.0F, -20.1F}}));
    // The far distance, touched, crossed and passed; and the near one.
    CHECK(volume.MaySee({.least = {-1.0F, 50.0F, -1.0F}, .most = {1.0F, 60.0F, 1.0F}}));
    CHECK(volume.MaySee({.least = {-1.0F, 40.0F, -1.0F}, .most = {1.0F, 60.0F, 1.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {-1.0F, 50.1F, -1.0F}, .most = {1.0F, 60.0F, 1.0F}}));
    CHECK(volume.MaySee({.least = {-0.1F, 1.0F, -0.1F}, .most = {0.1F, 2.0F, 0.1F}}));
    CHECK_FALSE(volume.MaySee({.least = {-0.1F, 1.0F, -0.1F}, .most = {0.1F, 1.9F, 0.1F}}));
    // Behind the eye. Its corners divided by w would fall in the middle of the image, upside down.
    CHECK_FALSE(volume.MaySee({.least = {-1.0F, -20.0F, -1.0F}, .most = {1.0F, -10.0F, 1.0F}}));
}

TEST_CASE("[0010-CA-18] a box around the eye, one that goes from behind it to ahead and one larger than all "
          "that is seen stay") {
    const ViewVolume volume(ToTheNorth());
    CHECK(volume.MaySee({.least = {-5.0F, -5.0F, -5.0F}, .most = {5.0F, 5.0F, 5.0F}}));
    // A strip that passes beside the eye. None of its corners is in the image, only its middle.
    CHECK(volume.MaySee({.least = {4.0F, -30.0F, -0.5F}, .most = {5.0F, 80.0F, 0.5F}}));
    CHECK(volume.MaySee({.least = {-900.0F, -900.0F, -900.0F}, .most = {900.0F, 900.0F, 900.0F}}));
    // A wall across the whole image, and a flat box, as level ground has.
    CHECK(volume.MaySee({.least = {-900.0F, 30.0F, -900.0F}, .most = {900.0F, 31.0F, 900.0F}}));
    CHECK(volume.MaySee({.least = {-900.0F, 10.0F, -3.0F}, .most = {900.0F, 900.0F, -3.0F}}));
}

TEST_CASE("[0010-CA-18] a box at the edge of the image stays far from the origin too, where the GPU rounds "
          "more") {
    // 0.0005 beyond the edge, at 60,000 from the origin: less than the step of a float there, 0.004.
    constexpr double kFar = 60'000.0;
    const DMat4 camera =
        nexum::core::Orthographic(-40.0, 40.0, -30.0, 30.0, 10.0, 110.0) *
        nexum::core::LookAt(DVec3{kFar - 40.0005, 0.0, 100.0}, DVec3{kFar - 40.0005, 0.0, 0.0}, kNorth);
    const ViewVolume volume(camera);
    constexpr float kEdge = 60'000.0F;
    CHECK(volume.MaySee({.least = {kEdge, 0.0F, 0.0F}, .most = {kEdge + 8.0F, 8.0F, 1.0F}}));
    CHECK_FALSE(volume.MaySee({.least = {kEdge + 1.0F, 0.0F, 0.0F}, .most = {kEdge + 8.0F, 8.0F, 1.0F}}));
}

TEST_CASE("[0010-CA-18] with a matrix that has a number that is not finite, nothing vanishes") {
    const WorldBox outside{.least = {500.0F, 500.0F, 500.0F}, .most = {501.0F, 501.0F, 501.0F}};
    CHECK_FALSE(ViewVolume(FromAbove()).MaySee(outside));
    for (const double number :
         {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        CAPTURE(number);
        // One of them in each row, so in every side.
        CHECK(ViewVolume(DMat4{number}).MaySee(outside));
        CHECK(ViewVolume(DMat4{number}).MaySee(WorldBox{}));
        CHECK(ViewVolume(FromAbove() * number).MaySee(outside));
    }
}

TEST_CASE("[0010-CA-18] every part of a ground with a piece in the image stays, from any camera") {
    // Always the same numbers: the engine of <random> gives the same ones on every system, and only it is
    // used.
    std::mt19937 random(20261231);
    const auto between = [&random](double least, double most) {
        return least + ((most - least) * (static_cast<double>(random()) / 4'294'967'296.0));
    };
    constexpr std::array<ImageSize, 3> kImages{
        {{.width = 900, .height = 500}, {.width = 300, .height = 900}, {.width = 1900, .height = 300}}};
    Counts counts;
    for (int land = 0; land < 4; ++land) {
        // From 3 x 3 parts to 5 x 4 of them, the last ones not whole.
        const GridSize size{.columns = static_cast<std::uint16_t>(40 + (random() % 40)),
                            .rows = static_cast<std::uint16_t>(40 + (random() % 20))};
        const std::vector<GroundPart> parts = PartsOf(Hills(size, random));
        for (int number = 0; number < 40; ++number) {
            // Near the ground, inside the boxes, and far; also with its target outside the map.
            const AerialCameraRules rules{.tiltDegrees = between(0.0, 89.0),
                                          .turnDegrees = between(-360.0, 360.0),
                                          .heightPerDistance = between(0.0, 1.5),
                                          .heightAdded = between(1.0, 40.0),
                                          .referenceFieldOfViewXDegrees = between(20.0, 100.0),
                                          .referenceAspect = 1.5,
                                          .nearDistance = between(0.5, 20.0),
                                          .farDistance = between(60.0, 600.0)};
            REQUIRE(rules.AreComplete());
            const DVec3 target{between(-100.0, (size.columns * double{kSide}) + 100.0),
                               between(-100.0, (size.rows * double{kSide}) + 100.0), between(0.0, 40.0)};
            const AerialCamera camera(rules, target, between(0.0, 300.0));
            Compare(counts, parts, camera, kImages.at(random() % kImages.size()));
        }
    }
    MESSAGE(counts.cameras, " cameras: of ", counts.parts, " parts, ", counts.seen,
            " have a piece in the image, and ", counts.kept, " are drawn");
    CHECK(counts.lost == 0);
    // The comparison sees both kinds, and what is drawn for nothing is little.
    CHECK(counts.seen > 300);
    CHECK(counts.kept < counts.parts * 3 / 4);
    CHECK(counts.kept < counts.seen * 5 / 4);
}
