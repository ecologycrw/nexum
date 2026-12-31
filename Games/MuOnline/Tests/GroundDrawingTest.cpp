// The ground of a map of the MU, from its cells to the picture of the GPU (CA-18 of slice 10): the choices of
// the MU for each cell, the parts of the kit, the ones that the camera of the MU sees, and the drawing of the
// engine. The picture with only those parts has to be the one with all of them, at every distance of the zoom
// that the player has, and what has no ground shows the background.
//
// The engine is tested apart from the kit, and the kit, apart from the engine: this is where both meet. The
// maps, the textures and the light are made in the test (INV-17).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "GpuOfTests.hpp"
#include "GroundOfTests.hpp"
#include "Mu/Ground/CameraTarget.hpp"
#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundVertices.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace {

using ground_of_tests::kMapSize;
using ground_of_tests::LayersOfTests;
using ground_of_tests::MapOfTests;
using ground_of_tests::MiddleOf;
using mu::ground::CameraTargetAt;
using mu::ground::kBackground;
using mu::ground::kCameraRules;
using mu::ground::kZoomDistances;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::Mat4;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::ImageSize;
using nexum::gridrpg::ViewVolume;
using nexum::render::GroundMeshHandle;
using nexum::render::GroundStore;
using nexum::render::MeshStore;
using nexum::render::OffscreenTarget;
using nexum::render::SceneList;
using nexum::render::TextureStack;
using nexum::render::TextureStore;

// The background by the knowledge center (docs/specs/formatos/chao-do-mapa-map.md, section 9).
constexpr Rgba8 kDarkGreen{.r = 10, .g = 20, .b = 14, .a = 255};

// As wide for its height as the window of the examples, 1280 x 768, and small, for the detectors of memory.
constexpr ImageSize kPicture{.width = 320, .height = 192};

template <typename T>
[[nodiscard]] T Taken(nexum::core::Result<T> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return *std::move(result);
}

// A texture of two colors in squares, none of them near the background, also under half of the light.
[[nodiscard]] Image Squares(std::uint32_t side, Rgba8 one, Rgba8 other) {
    Image image(side, side);
    for (std::uint32_t y = 0; y < side; ++y) {
        for (std::uint32_t x = 0; x < side; ++x) {
            image.At(x, y) = ((x / 16) + (y / 16)) % 2 == 0 ? one : other;
        }
    }
    return image;
}

[[nodiscard]] std::vector<Image> Textures() {
    return {Squares(64, {.r = 120, .g = 200, .b = 90, .a = 255}, {.r = 90, .g = 160, .b = 70, .a = 255}),
            Squares(128, {.r = 220, .g = 180, .b = 120, .a = 255}, {.r = 190, .g = 140, .b = 100, .a = 255}),
            Squares(64, {.r = 160, .g = 160, .b = 180, .a = 255}, {.r = 240, .g = 240, .b = 250, .a = 255})};
}

// A map in the stores of the GPU, as the opening of one will leave it: the parts and their boxes, the
// textures and the light.
class MapOnGpu {
public:
    MapOnGpu(const MapOfTests& map, const LayersOfTests& layers, const std::vector<std::uint8_t>& attributes)
        : m_gpu(gpu_of_tests::OpenGpu()), m_heights(map.Read()),
          m_meshes(Taken(MeshStore::Create(m_gpu->device, 1))),
          m_textures(Taken(TextureStore::Create(m_gpu->device, 1))),
          m_grounds(Taken(GroundStore::Create(m_gpu->device, {.meshes = 256, .textures = 1, .lights = 1}))),
          m_target(Taken(
              OffscreenTarget::Create(m_gpu->device, {.width = kPicture.width, .height = kPicture.height}))) {
        const std::vector<Image> textures = Textures();
        std::vector<Vec2> steps;
        for (const Image& texture : textures) {
            steps.push_back(
                mu::ground::TextureStepOf({.width = texture.Width(), .height = texture.Height()}));
        }
        const auto grid =
            Taken(nexum::gridrpg::AttributeGrid::FromValues(kMapSize.columns, kMapSize.rows, attributes));
        const auto surfaces = Taken(mu::ground::SurfacesOf(layers.View(), grid));
        m_parts = Taken(nexum::gridrpg::MakeGroundParts(
            m_heights, {.surfaces = surfaces, .topAlphas = layers.View().blend, .textureSteps = steps}));
        for (const GroundPart& part : m_parts) {
            m_handles.push_back(Taken(m_grounds.UploadMesh(mu::ground::VerticesOf(part.corners))));
        }
        // From half of the light to the whole of it.
        std::vector<Rgba8> light;
        for (std::size_t place = 0; place < kMapSize.CellCount(); ++place) {
            const auto level = static_cast<std::uint8_t>(128 + ((place * 37) % 128));
            light.push_back({.r = level, .g = level, .b = 255, .a = 255});
        }
        m_ground = {.textures = Taken(m_grounds.UploadTextures(Taken(TextureStack::Create(textures)))),
                    .light = Taken(
                        m_grounds.UploadLight({.columns = kMapSize.columns, .rows = kMapSize.rows}, light))};
    }

    [[nodiscard]] const HeightGrid& Heights() const { return m_heights; }
    [[nodiscard]] std::size_t PartCount() const { return m_parts.size(); }

    // The places of the parts that the camera sees.
    [[nodiscard]] std::vector<std::size_t> SeenBy(const AerialCamera& camera) const {
        const ViewVolume volume(camera.Projection(kPicture) * camera.View());
        std::vector<std::size_t> seen;
        for (std::size_t place = 0; place < m_parts.size(); ++place) {
            if (volume.MaySee(m_parts[place].box)) {
                seen.push_back(place);
            }
        }
        return seen;
    }

    [[nodiscard]] std::vector<std::size_t> All() const {
        std::vector<std::size_t> all;
        for (std::size_t place = 0; place < m_parts.size(); ++place) {
            all.push_back(place);
        }
        return all;
    }

    // The picture with these parts, which the frame counts.
    [[nodiscard]] Image Draw(const AerialCamera& camera, const std::vector<std::size_t>& parts) {
        const auto list = std::make_unique<SceneList>(kBackground);
        list->SetViewProjection(Mat4{camera.Projection(kPicture) * camera.View()});
        list->SetGround(m_ground);
        for (const std::size_t place : parts) {
            REQUIRE(list->AddGroundPart(m_handles.at(place)).has_value());
        }
        const auto drawn = m_target.DrawScene(*list, m_meshes, m_textures, m_grounds);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        CHECK(m_target.LastFrameStats().ground.draws ==
              (nexum::render::kFrameStatsEnabled ? parts.size() : 0U));
        return Taken(m_target.ReadImage());
    }

private:
    std::shared_ptr<gpu_of_tests::Gpu> m_gpu;
    HeightGrid m_heights;
    MeshStore m_meshes;
    TextureStore m_textures;
    GroundStore m_grounds;
    OffscreenTarget m_target;
    std::vector<GroundPart> m_parts;
    std::vector<GroundMeshHandle> m_handles;
    nexum::render::GroundDraw m_ground;
};

[[nodiscard]] std::size_t DifferentPixels(const Image& one, const Image& other) {
    REQUIRE(one.Pixels().size() == other.Pixels().size());
    std::size_t different = 0;
    for (std::size_t place = 0; place < one.Pixels().size(); ++place) {
        if (one.Pixels()[place] != other.Pixels()[place]) {
            ++different;
        }
    }
    return different;
}

// The camera of the game for someone in the middle of a cell.
[[nodiscard]] AerialCamera CameraOver(const HeightGrid& heights, GridCell cell, double distance) {
    return {kCameraRules, CameraTargetAt(heights, MiddleOf(cell)), distance};
}

// Hills, paths of the three textures that mix, a tower far higher than the eye and walls of the special
// height.
[[nodiscard]] MapOfTests HillyMap() {
    MapOfTests map(100.0F);
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const std::int32_t slope = std::abs((x % 24) - 12) + std::abs((y % 18) - 9);
            map.SetHeight({.x = x, .y = y}, static_cast<float>(slope * 14));
        }
    }
    map.SetHeight({.x = 135, .y = 121}, 2'600.0F);
    for (std::int32_t y = 124; y < 128; ++y) {
        map.SetAttribute({.x = 122, .y = y}, mu::world::kSpecialHeight);
    }
    return map;
}

[[nodiscard]] LayersOfTests MixedLayers() {
    LayersOfTests layers;
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const bool hasUpper = (x / 6) % 2 == 0;
            layers.SetTextures({.x = x, .y = y}, static_cast<std::uint8_t>((x / 9) % 3),
                               hasUpper ? static_cast<std::uint8_t>((y / 7) % 3)
                                        : mu::ground::kNoUpperTexture);
            layers.SetBlend({.x = x, .y = y}, static_cast<std::uint8_t>(((x * 60) + (y * 40)) % 250));
        }
    }
    return layers;
}

} // namespace

TEST_CASE("[0010-CA-18] the picture with only the parts that the camera of the game sees is the one with all "
          "of them, at the nearest and at the farthest distance of the zoom") {
    MapOnGpu map(HillyMap(), MixedLayers(), std::vector<std::uint8_t>(kMapSize.CellCount()));
    CHECK(map.PartCount() == 256);
    struct Place {
        std::string_view name;
        GridCell cell;
    };
    constexpr std::array<Place, 6> kPlaces{{{"the middle, below the tower", {.x = 128, .y = 128}},
                                            {"the first corner", {.x = 3, .y = 5}},
                                            {"the last corner", {.x = 252, .y = 251}},
                                            {"the side of the last column", {.x = 250, .y = 90}},
                                            {"the side of the last row", {.x = 60, .y = 253}},
                                            {"where four parts meet", {.x = 176, .y = 160}}}};
    for (const Place& place : kPlaces) {
        CAPTURE(place.name);
        for (const double distance : {kZoomDistances.front(), kZoomDistances.back()}) {
            CAPTURE(distance);
            const AerialCamera camera = CameraOver(map.Heights(), place.cell, distance);
            const std::vector<std::size_t> seen = map.SeenBy(camera);
            const Image whole = map.Draw(camera, map.All());
            CHECK(DifferentPixels(map.Draw(camera, seen), whole) == 0);
            // Only a few of the 256: a camera that sees too much would give the same picture too.
            CHECK(seen.size() >= 2);
            CHECK(seen.size() <= 9);
            MESSAGE(place.name, ", at ", distance, ": ", seen.size(), " of ", map.PartCount(), " parts");

            // The control: without the part where the character is, the picture is another.
            const auto under = static_cast<std::size_t>(((place.cell.y / 16) * 16) + (place.cell.x / 16));
            std::vector<std::size_t> fewer = seen;
            CHECK(std::erase(fewer, under) == 1);
            CHECK(DifferentPixels(map.Draw(camera, fewer), whole) > 100);
        }
    }
}

TEST_CASE("[0010-CA-18] a cell without ground, the outside of the map and its last column and row show the "
          "background, and nothing else does") {
    // Level ground, so that no hill hides a hole, with a hole of a single cell, one of 3 x 2 and one that
    // takes a whole part.
    std::vector<std::uint8_t> attributes(kMapSize.CellCount());
    const auto dig = [&attributes](GridCell first, GridCell last) {
        for (std::int32_t y = first.y; y <= last.y; ++y) {
            for (std::int32_t x = first.x; x <= last.x; ++x) {
                attributes[kMapSize.PlaceOf({.x = x, .y = y})] = mu::world::kNoGround | mu::world::kNoPassage;
            }
        }
    };
    dig({.x = 124, .y = 126}, {.x = 124, .y = 126});
    dig({.x = 126, .y = 129}, {.x = 128, .y = 130});
    dig({.x = 144, .y = 128}, {.x = 159, .y = 143});
    constexpr double kLevel = 165.0;
    MapOnGpu map(MapOfTests(static_cast<float>(kLevel)), MixedLayers(), attributes);
    CHECK(map.PartCount() == 255);

    // Whether there is ground at a place of the picture: where its line of sight goes through the level of
    // the ground, in which cell that is, and what the attributes say of the cell. The cells have 100 of side,
    // and the last ones that are drawn are 254.
    const auto hasGroundAt = [&](const AerialCamera& camera, float x, float y) {
        const DVec3 eye = camera.Eye();
        const DVec3 end = camera.PointSeenAt({x, y}, kPicture, kCameraRules.farDistance).value_or(eye);
        if (end.z >= kLevel) {
            return false;
        }
        const DVec3 point = eye + ((end - eye) * ((eye.z - kLevel) / (eye.z - end.z)));
        const GridCell cell{.x = static_cast<std::int32_t>(std::floor(point.x / 100.0)),
                            .y = static_cast<std::int32_t>(std::floor(point.y / 100.0))};
        return cell.x >= 0 && cell.y >= 0 && cell.x <= 254 && cell.y <= 254 &&
               attributes[kMapSize.PlaceOf(cell)] == 0;
    };
    struct Place {
        std::string_view name;
        GridCell cell;
        // At least so many of the pixels that are looked at are of the background, and so many of the ground.
        std::size_t empty;
        std::size_t covered;
    };
    constexpr std::array<Place, 5> kPlaces{{{"the holes", {.x = 128, .y = 128}, 500, 10'000},
                                            {"the hole of a whole part", {.x = 151, .y = 134}, 10'000, 500},
                                            {"the first corner", {.x = 3, .y = 5}, 2'000, 5'000},
                                            {"the last corner", {.x = 252, .y = 251}, 2'000, 5'000},
                                            {"the last column", {.x = 252, .y = 90}, 2'000, 5'000}}};
    for (const Place& place : kPlaces) {
        CAPTURE(place.name);
        const AerialCamera camera = CameraOver(map.Heights(), place.cell, kZoomDistances.front());
        const Image drawn = map.Draw(camera, map.SeenBy(camera));
        std::size_t empty = 0;
        std::size_t covered = 0;
        std::size_t wrong = 0;
        std::size_t unsure = 0;
        // Every other pixel, each way.
        for (std::uint32_t y = 0; y < kPicture.height; y += 2) {
            for (std::uint32_t x = 0; x < kPicture.width; x += 2) {
                const float middleX = static_cast<float>(x) + 0.5F;
                const float middleY = static_cast<float>(y) + 0.5F;
                const bool hasGround = hasGroundAt(camera, middleX, middleY);
                ++(hasGround ? covered : empty);
                if ((drawn.At(x, y) == kDarkGreen) != hasGround) {
                    continue;
                }
                // The center of a pixel at the edge of the ground may fall on either side.
                constexpr float kNudge = 0.05F;
                const bool isAtEdge = hasGroundAt(camera, middleX - kNudge, middleY - kNudge) != hasGround ||
                                      hasGroundAt(camera, middleX + kNudge, middleY + kNudge) != hasGround;
                ++(isAtEdge ? unsure : wrong);
            }
        }
        CHECK(wrong == 0);
        CHECK(unsure < 10);
        CHECK(empty >= place.empty);
        CHECK(covered >= place.covered);
    }

    // By hand, at the last corner of the map: the point (25,500, 25,500) is the end of the last cell that is
    // drawn, (254, 254). A quarter of a cell before it there is ground, and a quarter after it, in the last
    // column and in the last row, there is none.
    const AerialCamera camera = CameraOver(map.Heights(), {.x = 252, .y = 251}, kZoomDistances.front());
    const Image drawn = map.Draw(camera, map.SeenBy(camera));
    const auto colorAt = [&](double worldX, double worldY) {
        const DVec3 clip = nexum::core::ProjectPoint(camera.Projection(kPicture) * camera.View(),
                                                     DVec3{worldX, worldY, kLevel});
        return drawn.At(static_cast<std::uint32_t>((1.0 + clip.x) * 0.5 * kPicture.width),
                        static_cast<std::uint32_t>((1.0 - clip.y) * 0.5 * kPicture.height));
    };
    CHECK(colorAt(25'475.0, 25'475.0) != kDarkGreen);
    CHECK(colorAt(25'525.0, 25'400.0) == kDarkGreen);
    CHECK(colorAt(25'400.0, 25'525.0) == kDarkGreen);
}
