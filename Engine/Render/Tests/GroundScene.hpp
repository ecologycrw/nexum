#pragma once

// The scenes of the ground tests: a small ground made in the test, the same picture worked out on the CPU,
// and what draws it on the GPU.
//
// The picture of the CPU comes from the description of the ground (specs/0010-chao-em-3d/plan.md,
// "Comportamento: as texturas e a mistura" and "Comportamento: a luz do chão"), and what moves from the words
// of GroundMovement (SceneList.hpp), and not from the shaders: it follows a line from the eye through each
// pixel to the triangle it meets, in double, and never projects a vertex. Every number here is of the tests,
// and none is of a game.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render_tests {

// --- The ground of a test --------------------------------------------------------------------------------

// The side of a cell in the world, and how many texels of any texture it covers.
inline constexpr double kCellSide = 80.0;
inline constexpr double kTexelsPerCell = 8.0;

inline constexpr core::Rgba8 kGroundBackground{.r = 12, .g = 34, .b = 56, .a = 255};

// The light of a corner before it is cut: 1 is the whole light, and it may be above 1 or below 0.
using CornerLight = core::DVec3;

struct TestGround {
    // Where it starts in its map, in cells. The textures and the light go by the place in the whole map.
    std::uint32_t firstColumn = 0;
    std::uint32_t firstRow = 0;
    // How many cells it has.
    std::uint32_t columns = 0;
    std::uint32_t rows = 0;
    // One for each corner, row by row: columns + 1 in each row.
    std::vector<double> heights;
    std::vector<CornerLight> lights;
    std::vector<std::uint8_t> topAlphas;
    // One for each cell, row by row.
    std::vector<std::uint8_t> bases;
    std::vector<std::uint8_t> tops;
    // An empty one is missing.
    std::vector<core::Image> textures;
    // One for each cell, row by row, or none when every cell has ground.
    std::vector<bool> holes;
    // One for each cell, row by row, or none when every cell stands.
    std::vector<render::MovingTextures> moving;

    [[nodiscard]] bool IsHole(std::uint32_t column, std::uint32_t row) const {
        return !holes.empty() && holes[CellPlace(column, row)];
    }

    [[nodiscard]] render::MovingTextures MovingAt(std::uint32_t column, std::uint32_t row) const {
        return moving.empty() ? render::MovingTextures::None : moving[CellPlace(column, row)];
    }

    [[nodiscard]] std::size_t CornerPlace(std::uint32_t column, std::uint32_t row) const {
        return (std::size_t{row} * (columns + 1)) + column;
    }
    [[nodiscard]] std::size_t CellPlace(std::uint32_t column, std::uint32_t row) const {
        return (std::size_t{row} * columns) + column;
    }
};

// A flat ground under the whole light, with only the first texture.
inline TestGround FlatGround(std::uint32_t columns, std::uint32_t rows, std::vector<core::Image> textures) {
    const std::size_t corners = std::size_t{columns + 1} * (rows + 1);
    const std::size_t cells = std::size_t{columns} * rows;
    TestGround ground;
    ground.columns = columns;
    ground.rows = rows;
    ground.heights.assign(corners, 0.0);
    ground.lights.assign(corners, CornerLight{1.0, 1.0, 1.0});
    ground.topAlphas.assign(corners, 0);
    ground.bases.assign(cells, 0);
    ground.tops.assign(cells, 0);
    ground.textures = std::move(textures);
    return ground;
}

// A square at a constant height, its front up, in the world, of one color.
struct TestSquare {
    double left = 0.0;
    double bottom = 0.0;
    double right = 0.0;
    double top = 0.0;
    double z = 0.0;
    core::Rgba8 color;
    render::Blending blending = render::Blending::None;
};

struct GroundScene {
    TestGround ground;
    core::DMat4 viewProjection{1.0};
    // The ones that do not blend come first, as SceneList::DrawingOrder draws them.
    std::vector<TestSquare> squares;
    render::GroundMovement movement{};
};

// --- The picture on the CPU ------------------------------------------------------------------------------

// The line that a pixel shows, from the near end of what the camera sees to the far one.
struct SightLine {
    core::DVec3 from;
    core::DVec3 to;
};

inline SightLine LineThrough(const core::DMat4& unproject, render::TargetSize size, double x, double y) {
    const double right = (x / size.width * 2.0) - 1.0;
    const double up = 1.0 - (y / size.height * 2.0);
    return {.from = core::ProjectPoint(unproject, core::DVec3{right, up, 0.0}),
            .to = core::ProjectPoint(unproject, core::DVec3{right, up, 1.0})};
}

// The value of the corners (x, y), (x + 1, y), (x + 1, y + 1) and (x, y + 1) of a cell, in this order, spread
// over its two triangles, which share the side from (x, y) to (x + 1, y + 1). `across` and `along` go from 0
// to 1 in the cell. Below that side is the triangle of (x + 1, y); above it, that of (x, y + 1).
inline double Spread(const std::array<double, 4>& corners, bool below, double across, double along) {
    const auto [start, right, far, up] = corners;
    if (below) {
        return start + ((right - start) * across) + ((far - right) * along);
    }
    return start + ((far - up) * across) + ((up - start) * along);
}

// Where a line meets the ground: how far on the line, the cell and the place in it.
struct GroundPoint {
    double distance = 0.0;
    std::uint32_t column = 0;
    std::uint32_t row = 0;
    bool below = false;
    double across = 0.0;
    double along = 0.0;
};

// The corners of a cell around it, from (x, y), in columns and rows.
inline constexpr std::array<std::array<std::uint32_t, 2>, 4> kAroundCell{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};

template <typename Value>
std::array<double, 4> CornersOf(const TestGround& ground, std::uint32_t column, std::uint32_t row,
                                Value value) {
    return {value(ground.CornerPlace(column, row)), value(ground.CornerPlace(column + 1, row)),
            value(ground.CornerPlace(column + 1, row + 1)), value(ground.CornerPlace(column, row + 1))};
}

// The point where the line goes through one triangle of a cell from above, or nothing. The height of the line
// over the plane of the triangle changes evenly along it, so the line crosses the plane where it is 0.
inline std::optional<GroundPoint> MeetTriangle(const TestGround& ground, const SightLine& line,
                                               std::uint32_t column, std::uint32_t row, bool below) {
    const std::array<double, 4> heights =
        CornersOf(ground, column, row, [&ground](std::size_t place) { return ground.heights[place]; });
    const auto acrossAt = [&](const core::DVec3& point) {
        return (point.x / kCellSide) - ground.firstColumn - column;
    };
    const auto alongAt = [&](const core::DVec3& point) {
        return (point.y / kCellSide) - ground.firstRow - row;
    };
    const auto over = [&](const core::DVec3& point) {
        return point.z - Spread(heights, below, acrossAt(point), alongAt(point));
    };
    const double start = over(line.from);
    const double end = over(line.to);
    if (start <= 0.0 || end >= 0.0) {
        return std::nullopt;
    }
    const double distance = start / (start - end);
    const core::DVec3 point = line.from + ((line.to - line.from) * distance);
    const double across = acrossAt(point);
    const double along = alongAt(point);
    const bool inside = below ? along >= 0.0 && along <= across && across <= 1.0
                              : across >= 0.0 && across <= along && along <= 1.0;
    if (!inside) {
        return std::nullopt;
    }
    return GroundPoint{
        .distance = distance, .column = column, .row = row, .below = below, .across = across, .along = along};
}

// The cells of one direction that a stretch of the line goes over, from the first to one past the last.
struct CellRange {
    std::uint32_t first = 0;
    std::uint32_t end = 0;
};

inline CellRange CellsBetween(double one, double other, std::uint32_t firstOfGround, std::uint32_t count) {
    // A little more on each side, so that no rounding loses a cell.
    constexpr double kMargin = 0.001;
    const double low = std::floor((std::min(one, other) / kCellSide) - kMargin) - firstOfGround;
    const double high = std::floor((std::max(one, other) / kCellSide) + kMargin) - firstOfGround + 1.0;
    const double most = count;
    return {.first = static_cast<std::uint32_t>(std::clamp(low, 0.0, most)),
            .end = static_cast<std::uint32_t>(std::clamp(high, 0.0, most))};
}

// The nearest point of the ground on the line. Only the cells under the stretch of the line between the
// highest and the lowest corner of the ground can have it.
inline std::optional<GroundPoint> MeetGround(const TestGround& ground, const SightLine& line) {
    if (line.from.z <= line.to.z) {
        return std::nullopt;
    }
    const auto [lowest, highest] = std::ranges::minmax(ground.heights);
    const auto pointAt = [&line](double z) {
        return line.from + ((line.to - line.from) * ((line.from.z - z) / (line.from.z - line.to.z)));
    };
    const core::DVec3 enters = pointAt(highest);
    const core::DVec3 leaves = pointAt(lowest);
    const CellRange rows = CellsBetween(enters.y, leaves.y, ground.firstRow, ground.rows);
    const CellRange columns = CellsBetween(enters.x, leaves.x, ground.firstColumn, ground.columns);
    std::optional<GroundPoint> nearest;
    for (std::uint32_t row = rows.first; row < rows.end; ++row) {
        for (std::uint32_t column = columns.first; column < columns.end; ++column) {
            if (ground.IsHole(column, row)) {
                continue;
            }
            for (const bool below : {true, false}) {
                const auto point = MeetTriangle(ground, line, column, row, below);
                if (point && (!nearest || point->distance < nearest->distance)) {
                    nearest = point;
                }
            }
        }
    }
    return nearest;
}

// The texel of an image that repeats over the map: its column and its row, counted from the first corner of
// the map on.
struct TexelPlace {
    std::int64_t column = 0;
    std::int64_t row = 0;

    friend bool operator==(const TexelPlace&, const TexelPlace&) = default;
};

// How far a texture that moves is at the corners of a column of the map, in whole images.
struct Moved {
    double alongU = 0.0;
    double alongV = 0.0;
};

inline Moved MovedAt(const render::GroundMovement& movement, std::uint32_t mapColumn) {
    const double turns = double{movement.wavePhase} + (double{movement.wavePhasePerColumn} * mapColumn);
    return {.alongU = movement.drift,
            .alongV = movement.waveHeight * std::sin(2.0 * std::numbers::pi * turns)};
}

// The texel that a point of a cell shows of one of its textures: the places of the four corners in the image,
// each one moved by the wave of its column when the texture moves, spread over the triangle.
inline TexelPlace TexelPlaceOf(const TestGround& ground, const GroundPoint& point, const core::Image& image,
                               bool moves, const render::GroundMovement& movement) {
    std::array<double, 4> columns{};
    std::array<double, 4> rows{};
    for (std::size_t number = 0; number < kAroundCell.size(); ++number) {
        const std::uint32_t mapColumn = ground.firstColumn + point.column + kAroundCell.at(number)[0];
        const std::uint32_t mapRow = ground.firstRow + point.row + kAroundCell.at(number)[1];
        const Moved moved = moves ? MovedAt(movement, mapColumn) : Moved{};
        columns.at(number) = (mapColumn * kTexelsPerCell) + (moved.alongU * image.Width());
        rows.at(number) = (mapRow * kTexelsPerCell) + (moved.alongV * image.Height());
    }
    const auto texel = [&point](const std::array<double, 4>& corners) {
        return static_cast<std::int64_t>(std::floor(Spread(corners, point.below, point.across, point.along)));
    };
    return {.column = texel(columns), .row = texel(rows)};
}

// The texels that a point of the ground shows, of the texture at the base and of the one on top.
struct ShownTexels {
    TexelPlace base;
    TexelPlace top;

    friend bool operator==(const ShownTexels&, const ShownTexels&) = default;
};

inline ShownTexels ShownTexelsOf(const TestGround& ground, const render::GroundMovement& movement,
                                 const GroundPoint& point) {
    const std::size_t cell = ground.CellPlace(point.column, point.row);
    const render::MovingTextures moving = ground.MovingAt(point.column, point.row);
    const bool both = moving == render::MovingTextures::Both;
    return {.base = TexelPlaceOf(ground, point, ground.textures.at(ground.bases[cell]),
                                 both || moving == render::MovingTextures::Base, movement),
            .top = TexelPlaceOf(ground, point, ground.textures.at(ground.tops[cell]),
                                both || moving == render::MovingTextures::Top, movement)};
}

// The color of a pixel, each channel from 0 to 255.
inline core::DVec3 LevelsOf(core::Rgba8 color) {
    return {static_cast<double>(color.r), static_cast<double>(color.g), static_cast<double>(color.b)};
}

// The whole color of one texel, never mixed with the ones beside it. The columns of the image go with x, and
// its rows, from the top one, with y. Beyond its sides, also before the first ones, the image starts again.
inline core::DVec3 TexelColor(const core::Image& image, const TexelPlace& place) {
    if (image.Pixels().empty()) {
        return {255.0, 255.0, 255.0};
    }
    const auto within = [](std::int64_t texel, std::int64_t side) {
        return static_cast<std::uint32_t>(((texel % side) + side) % side);
    };
    return LevelsOf(image.At(within(place.column, image.Width()), within(place.row, image.Height())));
}

// The light of a corner on the screen: cut to 0 and 1 and brought down to a whole level of 8 bits, before it
// spreads.
inline double ScreenLight(double light) {
    return std::floor(std::clamp(light, 0.0, 1.0) * 255.0) / 255.0;
}

// The color of the ground at a point, from 0 to 255: the texture on top over the one at the base, by the part
// of the top that the corners give there, times the light that the corners give there.
inline core::DVec3 GroundColor(const TestGround& ground, const ShownTexels& texels,
                               const GroundPoint& point) {
    const auto spread = [&](const auto& value) {
        return Spread(CornersOf(ground, point.column, point.row, value), point.below, point.across,
                      point.along);
    };
    const std::size_t cell = ground.CellPlace(point.column, point.row);
    const core::DVec3 base = TexelColor(ground.textures.at(ground.bases[cell]), texels.base);
    const core::DVec3 top = TexelColor(ground.textures.at(ground.tops[cell]), texels.top);
    const double part = spread([&](std::size_t corner) { return ground.topAlphas[corner] / 255.0; });
    const core::DVec3 light{spread([&](std::size_t corner) { return ScreenLight(ground.lights[corner].x); }),
                            spread([&](std::size_t corner) { return ScreenLight(ground.lights[corner].y); }),
                            spread([&](std::size_t corner) { return ScreenLight(ground.lights[corner].z); })};
    return ((top * part) + (base * (1.0 - part))) * light;
}

// How far on the line the square is met from above, or nothing.
inline std::optional<double> MeetSquare(const TestSquare& square, const SightLine& line) {
    if (line.from.z <= square.z || line.to.z >= square.z) {
        return std::nullopt;
    }
    const double distance = (line.from.z - square.z) / (line.from.z - line.to.z);
    const core::DVec3 point = line.from + ((line.to - line.from) * distance);
    if (point.x < square.left || point.x > square.right || point.y < square.bottom || point.y > square.top) {
        return std::nullopt;
    }
    return distance;
}

inline core::DVec3 Over(const TestSquare& square, const core::DVec3& there) {
    const core::DVec3 color = LevelsOf(square.color);
    switch (square.blending) {
    case render::Blending::Alpha: {
        const double alpha = square.color.a / 255.0;
        return (color * alpha) + (there * (1.0 - alpha));
    }
    case render::Blending::Add:
        return {std::min(color.x + there.x, 255.0), std::min(color.y + there.y, 255.0),
                std::min(color.z + there.z, 255.0)};
    case render::Blending::None:
        break;
    }
    return color;
}

// What a line shows: the color, from 0 to 255, and what it depends on in steps, the texels of the ground, if
// it meets the ground, and the squares.
struct Sight {
    core::DVec3 color;
    std::optional<ShownTexels> texels;
    std::uint32_t squares = 0;
};

inline Sight Look(const GroundScene& scene, const SightLine& line) {
    Sight sight{.color = LevelsOf(kGroundBackground), .texels = {}, .squares = 0};
    double nearest = 1.0;
    if (const auto point = MeetGround(scene.ground, line)) {
        const ShownTexels texels = ShownTexelsOf(scene.ground, scene.movement, *point);
        sight.color = GroundColor(scene.ground, texels, *point);
        sight.texels = texels;
        nearest = point->distance;
    }
    for (std::size_t number = 0; number < scene.squares.size(); ++number) {
        const TestSquare& square = scene.squares[number];
        const auto distance = MeetSquare(square, line);
        if (!distance || *distance > nearest) {
            continue;
        }
        sight.color = Over(square, sight.color);
        sight.squares |= 1U << number;
        if (square.blending == render::Blending::None) {
            nearest = *distance;
        }
    }
    return sight;
}

// The picture of a scene, and which of its pixels every GPU has to draw the same way. A pixel whose center is
// at the border of two texels, or at the edge of the ground or of a square, may fall on either side: it does
// not count when a move of 1/20 of a pixel changes what it shows in a step.
struct ExpectedPicture {
    core::Image image;
    std::vector<bool> isSure;

    [[nodiscard]] std::size_t SurePixels() const {
        return static_cast<std::size_t>(std::ranges::count(isSure, true));
    }
};

inline ExpectedPicture ExpectedGround(const GroundScene& scene, render::TargetSize size) {
    constexpr double kNudge = 0.05;
    constexpr std::array<std::array<double, 2>, 4> kNudges{
        {{-kNudge, 0.0}, {kNudge, 0.0}, {0.0, -kNudge}, {0.0, kNudge}}};
    const core::DMat4 unproject = core::Inverse(scene.viewProjection);
    const auto channel = [](double value) { return static_cast<std::uint8_t>(std::lround(value)); };
    ExpectedPicture picture{.image = core::Image(size.width, size.height), .isSure = {}};
    for (std::uint32_t y = 0; y < size.height; ++y) {
        for (std::uint32_t x = 0; x < size.width; ++x) {
            const Sight sight = Look(scene, LineThrough(unproject, size, x + 0.5, y + 0.5));
            picture.image.At(x, y) = core::Rgba8{.r = channel(sight.color.x),
                                                 .g = channel(sight.color.y),
                                                 .b = channel(sight.color.z),
                                                 .a = 255};
            picture.isSure.push_back(std::ranges::all_of(kNudges, [&](const std::array<double, 2>& nudge) {
                const Sight beside =
                    Look(scene, LineThrough(unproject, size, x + 0.5 + nudge[0], y + 0.5 + nudge[1]));
                return beside.texels == sight.texels && beside.squares == sight.squares;
            }));
        }
    }
    return picture;
}

// --- The comparison --------------------------------------------------------------------------------------

// The plan lets each channel differ by one level: the GPU may round the other way.
inline constexpr int kGroundTolerance = 1;

inline int LargestStep(core::Rgba8 first, core::Rgba8 second) {
    return std::max({std::abs(first.r - second.r), std::abs(first.g - second.g), std::abs(first.b - second.b),
                     std::abs(first.a - second.a)});
}

// Checks the sure pixels of the picture, each channel within the tolerance, and names the first one beyond
// it. Returns the largest difference of a channel.
inline int CheckGroundImage(const core::Image& actual, const ExpectedPicture& expected) {
    REQUIRE(actual.Width() == expected.image.Width());
    REQUIRE(actual.Height() == expected.image.Height());
    int largest = 0;
    bool isNamed = false;
    for (std::uint32_t y = 0; y < actual.Height(); ++y) {
        for (std::uint32_t x = 0; x < actual.Width(); ++x) {
            if (!expected.isSure[(std::size_t{y} * actual.Width()) + x]) {
                continue;
            }
            const core::Rgba8 got = actual.At(x, y);
            const core::Rgba8 wanted = expected.image.At(x, y);
            const int step = LargestStep(got, wanted);
            largest = std::max(largest, step);
            if (step > kGroundTolerance && !isNamed) {
                isNamed = true;
                FAIL_CHECK("first different pixel at (", x, ", ", y, "): ", core::ToString(got),
                           " instead of ", core::ToString(wanted));
            }
        }
    }
    return largest;
}

// --- The same scene on the GPU ---------------------------------------------------------------------------

// Not square, so a swap of width and height shows up.
inline constexpr render::TargetSize kGroundTarget{.width = 128, .height = 96};

// The stores and the target of one test, in the order the engine requires.
struct GroundSetup {
    render::MeshStore meshes;
    render::TextureStore textures;
    render::GroundStore grounds;
    render::OffscreenTarget target;
};

template <typename T>
T Taken(core::Result<T> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

inline GroundSetup MakeGroundSetup(render::GpuDevice& device) {
    constexpr std::uint32_t kRoom = 32;
    return GroundSetup{
        Taken(render::MeshStore::Create(device, kRoom)), Taken(render::TextureStore::Create(device, kRoom)),
        Taken(render::GroundStore::Create(
            device, render::GroundCounts{.meshes = kRoom, .textures = kRoom, .lights = kRoom})),
        Taken(render::OffscreenTarget::Create(device, kGroundTarget))};
}

// The four vertices of a cell, around it from its corner (x, y).
inline std::array<render::GroundVertex, 4> CellVertices(const TestGround& ground, std::uint32_t column,
                                                        std::uint32_t row) {
    const std::uint8_t base = ground.bases[ground.CellPlace(column, row)];
    const std::uint8_t top = ground.tops[ground.CellPlace(column, row)];
    std::array<render::GroundVertex, 4> vertices;
    for (std::size_t number = 0; number < vertices.size(); ++number) {
        const std::uint32_t cornerColumn = column + kAroundCell.at(number)[0];
        const std::uint32_t cornerRow = row + kAroundCell.at(number)[1];
        const std::size_t place = ground.CornerPlace(cornerColumn, cornerRow);
        const std::uint32_t mapColumn = ground.firstColumn + cornerColumn;
        const std::uint32_t mapRow = ground.firstRow + cornerRow;
        const auto uvIn = [&](const core::Image& image) {
            const double width = image.Pixels().empty() ? 1.0 : image.Width();
            const double height = image.Pixels().empty() ? 1.0 : image.Height();
            return core::Vec2{static_cast<float>(mapColumn * kTexelsPerCell / width),
                              static_cast<float>(mapRow * kTexelsPerCell / height)};
        };
        vertices.at(number) = render::GroundVertex{
            .position =
                core::Vec3{core::DVec3{mapColumn * kCellSide, mapRow * kCellSide, ground.heights[place]}},
            .baseUv = uvIn(ground.textures.at(base)),
            .topUv = uvIn(ground.textures.at(top)),
            .lightColumn = static_cast<std::uint16_t>(mapColumn),
            .lightRow = static_cast<std::uint16_t>(mapRow),
            .baseTexture = base,
            .topTexture = top,
            .topAlpha = ground.topAlphas[place],
            .moving = ground.MovingAt(column, row)};
    }
    return vertices;
}

inline std::vector<render::GroundVertex> GroundVertices(const TestGround& ground) {
    std::vector<render::GroundVertex> vertices;
    for (std::uint32_t row = 0; row < ground.rows; ++row) {
        for (std::uint32_t column = 0; column < ground.columns; ++column) {
            std::ranges::copy(CellVertices(ground, column, row), std::back_inserter(vertices));
        }
    }
    return vertices;
}

// The light grid of the map of the ground, up to its last corner and two columns more, so that a row is not
// as long as the ground. The corners outside the ground are of a color that no picture has.
inline render::LightGridSize LightSize(const TestGround& ground) {
    return {.columns = ground.firstColumn + ground.columns + 3, .rows = ground.firstRow + ground.rows + 1};
}

// The bytes of the light as a game gives them: cut, and then brought down to a whole level.
inline std::vector<core::Rgba8> LightColors(const TestGround& ground) {
    constexpr core::Rgba8 kOutside{.r = 255, .g = 0, .b = 255, .a = 0};
    const auto level = [](double light) {
        return static_cast<std::uint8_t>(std::min(255.0, std::max(0.0, light) * 255.0));
    };
    const render::LightGridSize size = LightSize(ground);
    std::vector<core::Rgba8> colors(std::size_t{size.columns} * size.rows, kOutside);
    for (std::uint32_t row = 0; row <= ground.rows; ++row) {
        for (std::uint32_t column = 0; column <= ground.columns; ++column) {
            const CornerLight& light = ground.lights[ground.CornerPlace(column, row)];
            const std::size_t place =
                (std::size_t{ground.firstRow + row} * size.columns) + ground.firstColumn + column;
            // The alpha is not read, so each corner has another one.
            colors[place] = core::Rgba8{.r = level(light.x),
                                        .g = level(light.y),
                                        .b = level(light.z),
                                        .a = static_cast<std::uint8_t>(place * 7)};
        }
    }
    return colors;
}

// The ground in two parts, its textures and its light, on the GPU and in the list, with how far it moved.
inline void AddGround(GroundSetup& setup, render::SceneList& list, const TestGround& ground,
                      const render::GroundMovement& movement) {
    list.SetGround(render::GroundDraw{
        .textures = Taken(setup.grounds.UploadTextures(Taken(render::TextureStack::Create(ground.textures)))),
        .light = Taken(setup.grounds.UploadLight(LightSize(ground), LightColors(ground))),
        .movement = movement});
    const std::vector<render::GroundVertex> vertices = GroundVertices(ground);
    const std::size_t half = vertices.size() / 8 * 4;
    const std::span<const render::GroundVertex> all(vertices);
    for (const auto part : {all.first(half), all.subspan(half)}) {
        if (!part.empty()) {
            REQUIRE(list.AddGroundPart(Taken(setup.grounds.UploadMesh(part))).has_value());
        }
    }
}

inline void AddSquare(GroundSetup& setup, render::SceneList& list, const TestSquare& square) {
    const auto corner = [&square](double x, double y) {
        return render::MeshVertex{.position = core::Vec3{core::DVec3{x, y, square.z}},
                                  .normal = core::Vec3{0.0F, 0.0F, 1.0F},
                                  .uv = core::Vec2{0.0F, 0.0F},
                                  .positionBone = 0,
                                  .normalBone = 0};
    };
    const std::array vertices{corner(square.left, square.bottom), corner(square.right, square.bottom),
                              corner(square.right, square.top), corner(square.left, square.top)};
    constexpr std::array<std::uint32_t, 6> kTriangles{0, 1, 2, 0, 2, 3};
    const render::MeshDraw draw{
        .mesh = Taken(setup.meshes.Upload(vertices, kTriangles)),
        .texture = Taken(setup.textures.Upload(core::Image(1, 1, square.color))),
        .firstBone = 0,
        .light =
            render::MeshLight{.color = core::Vec3{1.0F, 1.0F, 1.0F}, .alpha = 1.0F, .usesDirection = true},
        .material = render::MeshMaterial{.blending = square.blending,
                                         .twoSided = false,
                                         .writesDepth = square.blending == render::Blending::None,
                                         .cut = -1.0F}};
    REQUIRE(list.Add(draw).has_value());
}

// The light of the scene, which gives a square that looks up its whole color, 0.25 x 2 + 0.5. It says nothing
// of the ground, and a mesh drawn after a ground still has it.
inline constexpr render::SceneLight kSquareLight{
    .direction = core::Vec3{0.0F, 0.0F, 2.0F}, .scale = 0.25F, .offset = 0.5F, .minimum = 0.0F};

// The whole scene in a list. The matrix of the camera is rounded once, as the camera of a game does.
inline render::SceneList MakeGroundList(GroundSetup& setup, const GroundScene& scene) {
    render::SceneList list(kGroundBackground);
    list.SetViewProjection(core::Mat4{scene.viewProjection});
    list.SetLight(kSquareLight);
    AddGround(setup, list, scene.ground, scene.movement);
    if (!scene.squares.empty()) {
        const std::array still{render::PaletteBone{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}}};
        REQUIRE(list.AddBones(still).has_value());
    }
    for (const TestSquare& square : scene.squares) {
        AddSquare(setup, list, square);
    }
    return list;
}

inline core::Image DrawGround(GroundSetup& setup, const render::SceneList& list) {
    const auto drawn = setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    return Taken(setup.target.ReadImage());
}

} // namespace nexum::render_tests
