// The ground of the real Lorencia against the knowledge center, only on the computer of the developer, with
// the cache that NEXUM_REAL_CACHE names (RealCache.hpp). The map comes from the loading of the ground, as in
// the map tool: read by a worker and sent to the GPU. "The spec" is the spec of the ground of a map of the
// knowledge center (docs/specs/formatos/chao-do-mapa-map.md), base c405ae907 of the client, which the plan of
// slice 10 names.
//
// What the program says is compared with numbers that the knowledge center measured, or with what the test
// works out from the spec and from the files of the cache, without the code that it checks:
// - CA-14: how many corners the light on the slopes darkens, in each of the two choices (section 6.4);
// - CA-15: the cell under the mouse at 100 points of the screen, against the search of the original, which
//   looks at the two triangles of every cell (section 5);
// - CA-24: the color of a cell beside the bridge, against the one of a picture of MuMain (section 6.3).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "CameraOfThePlan.hpp"
#include "GpuOfTests.hpp"
#include "MemorySource.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/CameraTarget.hpp"
#include "Mu/Ground/GroundLight.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundScene.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "RealCache.hpp"

namespace {

using camera_of_the_plan::PlaceOf;
using camera_of_the_plan::PointAt;
using mu::ground::LoadedGround;
using mu::ground::SlopeLight;
using nexum::assets::Vfs;
using nexum::core::DVec3;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GroundHit;
using real_cache::RealCacheOrSkip;

// The folder of Lorencia, and the size of a map.
constexpr std::uint32_t kLorencia = 1;
constexpr std::int32_t kSide = 256;
constexpr double kCellSide = 100.0;

// The window of the pictures and of the clicks of the spec, and the distance of its camera (section 10).
constexpr nexum::gridrpg::ImageSize kWindow{.width = 1280, .height = 768};
constexpr double kDistance = 1'300.0;

template <typename T>
[[nodiscard]] T Taken(nexum::core::Result<T> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return *std::move(result);
}

[[nodiscard]] constexpr std::size_t PlaceIn(std::int32_t x, std::int32_t y) {
    return (static_cast<std::size_t>(y) * kSide) + static_cast<std::size_t>(x);
}

// A file of the cache, up to 1 MB, which is more than any of these has.
[[nodiscard]] std::vector<std::byte> ReadFile(const Vfs& vfs, const std::string& path) {
    constexpr std::size_t kLargest = std::size_t{1} << 20;
    auto bytes = vfs.Read(path, kLargest);
    REQUIRE_MESSAGE(bytes.has_value(), path, ": ", (bytes ? "" : bytes.error().message));
    return *std::move(bytes);
}

// Lorencia as the loading of the ground leaves it, whole on the GPU.
class Lorencia {
public:
    explicit Lorencia(const Vfs& vfs)
        : m_gpu(gpu_of_tests::OpenGpu()),
          m_store(Taken(nexum::render::GroundStore::Create(m_gpu->device, mu::ground::kGroundRoom))),
          m_workers(Taken(nexum::jobs::JobSystem::Start({}))), m_loading(*m_workers, &vfs, m_store, m_log) {
        m_loading.Open({.folder = kLorencia, .grid = kLorencia});
        const nexum::time::MonotonicClock clock;
        while (!m_loading.Asked().ground && m_loading.Asked().refusal.empty() &&
               clock.Elapsed() < memory_source::kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
            static_cast<void>(m_workers->Poll());
            m_loading.Step();
        }
        REQUIRE_MESSAGE(m_loading.Asked().ground.has_value(), m_loading.Asked().refusal);
    }

    [[nodiscard]] const LoadedGround& Ground() const { return *m_loading.Asked().ground; }

    void UseSlopes(SlopeLight choice) { m_loading.UseSlopes(choice); }

    // The picture of this camera, with the water where it starts.
    [[nodiscard]] nexum::core::Image Draw(const AerialCamera& camera) {
        auto meshes = Taken(nexum::render::MeshStore::Create(m_gpu->device, 1));
        auto textures = Taken(nexum::render::TextureStore::Create(m_gpu->device, 1));
        auto target = Taken(nexum::render::OffscreenTarget::Create(
            m_gpu->device, {.width = kWindow.width, .height = kWindow.height}));
        const auto scene = std::make_unique<nexum::render::SceneList>(mu::ground::kBackground);
        mu::ground::ShowGround(Ground(), camera.Projection(kWindow) * camera.View(), {}, *scene);
        const auto drawn = target.DrawScene(*scene, meshes, textures, m_store);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        return Taken(target.ReadImage());
    }

private:
    nexum::test_support::MemoryLogSink m_sink;
    nexum::debug::Logger m_log{m_sink};
    std::shared_ptr<gpu_of_tests::Gpu> m_gpu;
    nexum::render::GroundStore m_store;
    std::unique_ptr<nexum::jobs::JobSystem> m_workers;
    mu::ground::GroundLoading m_loading;
};

// The heights of Lorencia straight from their file: neither the loading nor the grid of the kit is asked. The
// map has no cell of a special height (the spec, section 9, and the plan, "A luz do chão").
class HeightsOfFile {
public:
    explicit HeightsOfFile(const Vfs& vfs)
        : m_field(Taken(nexum::assets::ParseHeightField(
              ReadFile(vfs, mu::assets::HeightFieldCacheName("world1/terrainheight"))))) {
        REQUIRE(m_field.columns == kSide);
        REQUIRE(m_field.rows == kSide);
    }

    [[nodiscard]] double At(std::int32_t x, std::int32_t y) const { return m_field.heights[PlaceIn(x, y)]; }

    // The point of a corner in the world.
    [[nodiscard]] DVec3 Corner(std::int32_t x, std::int32_t y) const {
        return {x * kCellSide, y * kCellSide, At(x, y)};
    }

    // The middle of a cell, at the height of whoever stands there: the mix of its four corners.
    [[nodiscard]] DVec3 MiddleOf(GridCell cell) const {
        return {(cell.x + 0.5) * kCellSide, (cell.y + 0.5) * kCellSide,
                (At(cell.x, cell.y) + At(cell.x + 1, cell.y) + At(cell.x, cell.y + 1) +
                 At(cell.x + 1, cell.y + 1)) /
                    4.0};
    }

    // How far apart the two ways of cutting a cell into triangles are, at its middle.
    [[nodiscard]] double TwistOf(GridCell cell) const {
        return std::abs(At(cell.x, cell.y) + At(cell.x + 1, cell.y + 1) - At(cell.x + 1, cell.y) -
                        At(cell.x, cell.y + 1)) /
               2.0;
    }

private:
    nexum::assets::HeightField m_field;
};

// The search of the original for the ground under the mouse (the spec, section 5), by the description alone.
using Triangle = std::array<DVec3, 3>;

// The diagonal that cuts a cell into its triangles A and B.
enum class Diagonal : std::uint8_t {
    // From (x, y) to (x + 1, y + 1), as in the original.
    OfTheOriginal,
    // From (x + 1, y) to (x, y + 1), which would be wrong.
    TheOther,
};

[[nodiscard]] std::array<Triangle, 2> TrianglesOf(const HeightsOfFile& heights, GridCell cell,
                                                  Diagonal diagonal) {
    const DVec3 first = heights.Corner(cell.x, cell.y);
    const DVec3 alongX = heights.Corner(cell.x + 1, cell.y);
    const DVec3 across = heights.Corner(cell.x + 1, cell.y + 1);
    const DVec3 alongY = heights.Corner(cell.x, cell.y + 1);
    if (diagonal == Diagonal::OfTheOriginal) {
        return {{{first, alongX, across}, {first, across, alongY}}};
    }
    return {{{first, alongX, alongY}, {alongX, across, alongY}}};
}

// Whether a point of the plane of a triangle is strictly inside it. Every triangle of the ground goes around
// to the left, seen from above, so the inside is on the left of each of its edges.
[[nodiscard]] bool IsInside(const Triangle& triangle, const DVec3& point) {
    for (std::size_t edge = 0; edge < triangle.size(); ++edge) {
        const DVec3& from = triangle.at(edge);
        const DVec3 way = triangle.at((edge + 1) % triangle.size()) - from;
        if ((way.x * (point.y - from.y)) - (way.y * (point.x - from.x)) <= 0.0) {
            return false;
        }
    }
    return true;
}

// The line of sight of a place on the screen, up to 3,000 straight ahead of the camera, and the nearest point
// that the search found on it so far.
class SearchOfTheOriginal {
public:
    SearchOfTheOriginal(const camera_of_the_plan::Camera& camera, Vec2 mouse)
        : m_eye(PointAt(camera, mouse, 0.0)), m_way(PointAt(camera, mouse, 3'000.0) - m_eye) {}

    // Looks at the two triangles of every cell that the line may pass over, the ones in the rectangle around
    // it seen from above: no other triangle has a point of it.
    [[nodiscard]] std::optional<GroundHit> Find(const HeightsOfFile& heights, Diagonal diagonal) {
        const auto [firstX, lastX] = CellsBetween(m_eye.x, m_eye.x + m_way.x);
        const auto [firstY, lastY] = CellsBetween(m_eye.y, m_eye.y + m_way.y);
        for (std::int32_t y = firstY; y <= lastY; ++y) {
            for (std::int32_t x = firstX; x <= lastX; ++x) {
                for (const Triangle& triangle : TrianglesOf(heights, {.x = x, .y = y}, diagonal)) {
                    LookAt(triangle);
                }
            }
        }
        if (!m_best) {
            return std::nullopt;
        }
        return GroundHit{.cell = {.x = CellOf(m_best->x), .y = CellOf(m_best->y)}, .point = *m_best};
    }

private:
    [[nodiscard]] static std::int32_t CellOf(double place) {
        return static_cast<std::int32_t>(std::floor(place / kCellSide));
    }

    // The cells that are drawn, from the first to the last one between two places of a side of the map.
    [[nodiscard]] static std::pair<std::int32_t, std::int32_t> CellsBetween(double from, double to) {
        constexpr std::int32_t kLast = kSide - 2;
        return {std::clamp(CellOf(std::min(from, to)), 0, kLast),
                std::clamp(CellOf(std::max(from, to)), 0, kLast)};
    }

    void LookAt(const Triangle& triangle) {
        const DVec3 up = nexum::core::Cross(triangle[1] - triangle[0], triangle[2] - triangle[0]);
        const double towards = nexum::core::Dot(up, m_way);
        // Only a line that comes from the front of the triangle counts.
        if (towards >= 0.0) {
            return;
        }
        const double part = nexum::core::Dot(up, triangle[0] - m_eye) / towards;
        if (part < 0.0 || part > m_bestPart) {
            return;
        }
        const DVec3 point = m_eye + (m_way * part);
        if (IsInside(triangle, point)) {
            m_best = point;
            m_bestPart = part;
        }
    }

    DVec3 m_eye;
    DVec3 m_way;
    std::optional<DVec3> m_best;
    double m_bestPart = 1.0;
};

// A point of the screen, with the character in the middle of a cell.
struct PointOfTheScreen {
    GridCell hero;
    Vec2 mouse;
};

// The camera of the plan over a character, in the whole window.
[[nodiscard]] camera_of_the_plan::Camera CameraOver(const HeightsOfFile& heights, GridCell hero) {
    return {.target = heights.MiddleOf(hero),
            .area = {.x = 0, .y = 0, .width = kWindow.width, .height = kWindow.height},
            .distance = kDistance};
}

// The camera of the game over the same character, as the map tool has it.
[[nodiscard]] AerialCamera CameraOfTheGame(const nexum::gridrpg::HeightGrid& heights, GridCell hero) {
    const Vec2 middle{(static_cast<float>(hero.x) + 0.5F) * heights.CellSide(),
                      (static_cast<float>(hero.y) + 0.5F) * heights.CellSide()};
    return {mu::ground::kCameraRules, mu::ground::CameraTargetAt(heights, middle), kDistance};
}

constexpr std::size_t kHalfOfThePoints = 50;

// 50 points all over the map, with the mouse all over the window.
void AddPointsOfTheWholeMap(std::vector<PointOfTheScreen>& points) {
    for (std::int32_t index = 0; index < static_cast<std::int32_t>(kHalfOfThePoints); ++index) {
        // Far enough from the edges for the whole window to show the map.
        const GridCell hero{.x = 30 + (21 * (index % 10)), .y = 30 + (48 * (index / 10))};
        points.push_back({.hero = hero,
                          .mouse = {static_cast<float>(40 + ((index * 367) % 1200)) + 0.25F,
                                    static_cast<float>(30 + ((index * 211) % 700)) + 0.25F}});
    }
}

// 50 points on the cells where the diagonal matters most, such as the corners of the walls of the river, each
// one a few cells away from the character, to another side each time.
void AddPointsOfTwistedCells(const HeightsOfFile& heights, std::vector<PointOfTheScreen>& points) {
    constexpr double kTwisted = 50.0;
    std::vector<GridCell> twisted;
    for (std::int32_t y = 20; y < kSide - 20; ++y) {
        for (std::int32_t x = 20; x < kSide - 20; ++x) {
            if (heights.TwistOf({.x = x, .y = y}) > kTwisted) {
                twisted.push_back({.x = x, .y = y});
            }
        }
    }
    REQUIRE(twisted.size() >= kHalfOfThePoints);
    for (std::size_t index = 0; index < kHalfOfThePoints; ++index) {
        const GridCell cell = twisted[index * twisted.size() / kHalfOfThePoints];
        const auto turn = static_cast<std::int32_t>(index);
        const GridCell hero{.x = cell.x + (turn % 9) - 4, .y = cell.y + (turn % 7) - 3};
        const auto mouse = PlaceOf(CameraOver(heights, hero), heights.MiddleOf(cell));
        REQUIRE(mouse.has_value());
        points.push_back({.hero = hero, .mouse = *mouse});
    }
}

// What the light on the slopes does to the corners of a map.
struct SlopeCounts {
    // The corners that keep less than their whole light, and less than half of it. The knowledge center
    // allows a millionth for the rounding.
    std::size_t belowOne = 0;
    std::size_t belowHalf = 0;
    // The corners that are darker than in the image of the light.
    std::size_t darker = 0;
    // The ones that keep less than their light and are not darker, because they are black in the image.
    std::size_t alreadyBlack = 0;
};

[[nodiscard]] SlopeCounts CountSlopes(const LoadedGround& ground, const std::vector<Rgba8>& image,
                                      SlopeLight choice) {
    constexpr double kRounding = 1e-6;
    constexpr float kKept = 1.0F - static_cast<float>(kRounding);
    const auto rule = mu::ground::SlopeRuleOf(choice, kLorencia);
    const auto lights = ground.light.Base();
    REQUIRE(lights.size() == image.size());
    SlopeCounts counts;
    for (std::int32_t y = 0; y < kSide; ++y) {
        for (std::int32_t x = 0; x < kSide; ++x) {
            const double factor =
                rule ? nexum::gridrpg::SlopeFactorAt(ground.heights, *rule, {.x = x, .y = y}) : 1.0;
            const Vec3& light = lights[PlaceIn(x, y)];
            const Rgba8 given = image[PlaceIn(x, y)];
            const bool isDarker = light.x < static_cast<float>(given.r) * kKept ||
                                  light.y < static_cast<float>(given.g) * kKept ||
                                  light.z < static_cast<float>(given.b) * kKept;
            const bool isBelowOne = factor < 1.0 - kRounding;
            counts.belowOne += isBelowOne ? 1U : 0U;
            counts.belowHalf += factor < 0.5 - kRounding ? 1U : 0U;
            counts.darker += isDarker ? 1U : 0U;
            counts.alreadyBlack += isBelowOne && given.r == 0 && given.g == 0 && given.b == 0 ? 1U : 0U;
        }
    }
    return counts;
}

// The light of each corner straight from the image of the cache: the row y = 0 is the one at the bottom (the
// spec, section 6.1).
[[nodiscard]] std::vector<Rgba8> ImageOfTheLight(const Vfs& vfs) {
    const auto texture = Taken(
        nexum::assets::ParseTexture(ReadFile(vfs, mu::assets::TextureCacheName("world1/terrainlight.jpg"))));
    REQUIRE(texture.image.Width() == kSide);
    REQUIRE(texture.image.Height() == kSide);
    std::vector<Rgba8> corners;
    for (std::uint32_t y = 0; y < kSide; ++y) {
        for (std::uint32_t x = 0; x < kSide; ++x) {
            corners.push_back(texture.image.At(x, kSide - 1 - y));
        }
    }
    return corners;
}

// The mean color of the pixels of a level cell of the map, by the places where the camera of the plan puts
// its four corners. Nothing of the ground hides the cell.
[[nodiscard]] std::array<double, 3> MeanColorOf(const nexum::core::Image& picture,
                                                const HeightsOfFile& heights,
                                                const camera_of_the_plan::Camera& camera, GridCell cell) {
    std::array<Vec2, 4> corners{};
    const std::array<DVec3, 4> points{heights.Corner(cell.x, cell.y), heights.Corner(cell.x + 1, cell.y),
                                      heights.Corner(cell.x + 1, cell.y + 1),
                                      heights.Corner(cell.x, cell.y + 1)};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        CHECK(points.at(corner).z == points.front().z);
        const auto place = PlaceOf(camera, points.at(corner));
        REQUIRE(place.has_value());
        corners.at(corner) = *place;
    }
    std::array<double, 3> sum{};
    double pixels = 0.0;
    for (std::uint32_t y = 0; y < picture.Height(); ++y) {
        for (std::uint32_t x = 0; x < picture.Width(); ++x) {
            const Vec2 middle{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
            bool isInside = true;
            for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                const Vec2 from = corners.at(corner);
                const Vec2 way = corners.at((corner + 1) % corners.size()) - from;
                // The corners go around to the left, and the rows of the picture go down.
                isInside = isInside && (way.x * (middle.y - from.y)) - (way.y * (middle.x - from.x)) < 0.0F;
            }
            if (isInside) {
                const Rgba8 color = picture.At(x, y);
                sum[0] += color.r;
                sum[1] += color.g;
                sum[2] += color.b;
                pixels += 1.0;
            }
        }
    }
    REQUIRE(pixels > 1'000.0);
    return {sum[0] / pixels, sum[1] / pixels, sum[2] / pixels};
}

} // namespace

TEST_CASE(
    "[0010-CA-14] in the real Lorencia, no corner is darker in the choice of MuMain, and the slopes take "
    "light from 15,310 in the one of 2021") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    Lorencia lorencia(*vfs);
    const std::vector<Rgba8> image = ImageOfTheLight(*vfs);
    CHECK(lorencia.Ground().light.Base().size() == 65'536);
    const auto checkMuMain = [&] {
        const SlopeCounts counts = CountSlopes(lorencia.Ground(), image, SlopeLight::MuMain);
        CHECK(counts.belowOne == 0);
        CHECK(counts.darker == 0);
    };
    // The choice that the loading starts with.
    checkMuMain();

    lorencia.UseSlopes(SlopeLight::Source2021);
    const SlopeCounts counts = CountSlopes(lorencia.Ground(), image, SlopeLight::Source2021);
    CHECK(counts.belowOne == 15'310);
    CHECK(counts.belowHalf == 938);
    // Each of them is darker on the screen too, but for the ones that are black in the image of the light.
    CHECK(counts.darker == counts.belowOne - counts.alreadyBlack);
    CHECK(counts.alreadyBlack == 574);

    lorencia.UseSlopes(SlopeLight::MuMain);
    checkMuMain();
}

TEST_CASE(
    "[0010-CA-15] at 100 points of the screen all over the real Lorencia, the ground under the mouse is "
    "the one that the search of the original finds, triangle by triangle") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    const Lorencia lorencia(*vfs);
    const nexum::gridrpg::HeightGrid& ground = lorencia.Ground().heights;
    const HeightsOfFile heights(*vfs);
    std::vector<PointOfTheScreen> points;
    AddPointsOfTheWholeMap(points);
    AddPointsOfTwistedCells(heights, points);
    REQUIRE(points.size() == 100);

    std::size_t cellsByTheDiagonal = 0;
    for (const PointOfTheScreen& point : points) {
        CAPTURE(point.hero.x);
        CAPTURE(point.hero.y);
        CAPTURE(point.mouse.x);
        CAPTURE(point.mouse.y);
        const camera_of_the_plan::Camera plan = CameraOver(heights, point.hero);
        const auto expected = SearchOfTheOriginal(plan, point.mouse).Find(heights, Diagonal::OfTheOriginal);
        REQUIRE(expected.has_value());

        // As the map tool asks for it (Mu/MapTool/GroundPicture.hpp).
        const AerialCamera camera = CameraOfTheGame(ground, point.hero);
        const auto farthest = camera.PointSeenAt(point.mouse, kWindow, mu::ground::kMouseReach);
        REQUIRE(farthest.has_value());
        const auto found = nexum::gridrpg::FindGround(ground, {.start = camera.Eye(), .end = *farthest});
        REQUIRE(found.has_value());
        CHECK(found->cell == expected->cell);
        // The two cameras are worked out apart, in double, so only the rounding is between the two points.
        CHECK(nexum::core::Length(found->point - expected->point) < 0.001);

        const auto wrong = SearchOfTheOriginal(plan, point.mouse).Find(heights, Diagonal::TheOther);
        if (!wrong || !(wrong->cell == expected->cell)) {
            ++cellsByTheDiagonal;
        }
    }
    // The points are ones where a wrong diagonal would be seen in the cell, and not only in the point.
    CHECK(cellsByTheDiagonal >= 10);
}

TEST_CASE("[0010-CA-24] beside the bridge of the real Lorencia, the cell (163, 129) has the color that the "
          "knowledge center measured in a picture of MuMain") {
    const Vfs* vfs = RealCacheOrSkip();
    if (vfs == nullptr) {
        return;
    }
    // The picture was taken in a window of 1,280 x 768, with the character in the cell (166, 127) (the spec,
    // section 11.5), and the mean color of the cell in it is this one (section 6.3).
    constexpr GridCell kHero{.x = 166, .y = 127};
    constexpr GridCell kCell{.x = 163, .y = 129};
    constexpr std::array<double, 3> kColorOfThePicture{123.0, 108.0, 78.0};
    constexpr double kMostApart = 3.0;
    Lorencia lorencia(*vfs);
    const HeightsOfFile heights(*vfs);
    const AerialCamera camera = CameraOfTheGame(lorencia.Ground().heights, kHero);
    // The most that a color is apart from the one of the picture, in any channel.
    const auto apart = [&] {
        const std::array<double, 3> color =
            MeanColorOf(lorencia.Draw(camera), heights, CameraOver(heights, kHero), kCell);
        MESSAGE("the mean color of the cell: ", color[0], ", ", color[1], ", ", color[2]);
        double most = 0.0;
        for (std::size_t channel = 0; channel < color.size(); ++channel) {
            most = std::max(most, std::abs(color.at(channel) - kColorOfThePicture.at(channel)));
        }
        return most;
    };
    CHECK(apart() <= kMostApart);
    // The other choice for the slopes is far from the picture, so the cell tells the two apart.
    lorencia.UseSlopes(SlopeLight::Source2021);
    CHECK(apart() > 10.0 * kMostApart);
}
