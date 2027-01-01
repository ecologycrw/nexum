// The capture of the ground of a map of the cache (Mu/MapTool/GroundCapture.hpp, CA-20 of slice 10): the
// image, against the same ground drawn here from the pieces of the loading, for the cell of --at and without
// it, with the light of MuMain and the water of a fixed moment; and each cache whose ground cannot be drawn,
// with the reason. The caches are made in the tests (INV-17). The options of the command line are in
// ClientOptionsTest.cpp.
#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GpuOfTests.hpp"
#include "GroundOnGpu.hpp"
#include "GroundTestCache.hpp"
#include "MapTestCache.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/MapTool/GroundCapture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace {

using ground_of_tests::Taken;
using ground_test_cache::FilesOf;
using ground_test_cache::GroundPath;
using ground_test_cache::MapOfCache;
using ground_test_cache::PlainMap;
using ground_test_cache::Without;
using map_test_cache::CacheFile;
using map_test_cache::OpenCache;
using mu::maptool::CaptureGround;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::gridrpg::GridCell;

constexpr nexum::gridrpg::GridSize kSize{.columns = 60, .rows = 50};

// A map with rivers, whose water moves, slopes, which the light of MuMain leaves alone, and a light of its
// own at each corner.
[[nodiscard]] MapOfCache MapWithRivers() {
    MapOfCache map = PlainMap(3, kSize);
    Image water(16, 16);
    for (std::uint32_t y = 0; y < 16; ++y) {
        for (std::uint32_t x = 0; x < 16; ++x) {
            water.At(x, y) = {.r = 20,
                              .g = static_cast<std::uint8_t>(60 + (x * 10)),
                              .b = static_cast<std::uint8_t>(90 + (y * 10)),
                              .a = 255};
        }
    }
    map.textures.push_back({.number = mu::ground::kWaterTexture,
                            .image = std::move(water),
                            .original = {.width = 16, .height = 16}});
    for (std::int32_t y = 0; y < kSize.rows; ++y) {
        for (std::int32_t x = 0; x < kSize.columns; ++x) {
            const std::size_t place = kSize.PlaceOf({.x = x, .y = y});
            map.heights[place] = 165.0F + (70.0F * std::sin(static_cast<float>(x + y) * 0.6F));
            if ((x + 5) / 9 % 2 == 0) {
                map.lower[place] = mu::ground::kWaterTexture;
            }
            const auto shade = static_cast<std::uint8_t>(140 + (((x * 7) + (y * 5)) % 110));
            map.light.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(kSize.rows - 1 - y)) = {
                .r = shade, .g = shade, .b = 200, .a = 255};
        }
    }
    return map;
}

// The files, with the index of this map and of the map 9, which has no file and comes after it.
[[nodiscard]] std::vector<CacheFile> CacheOf(std::vector<CacheFile> files, std::uint32_t folder) {
    files.push_back(map_test_cache::IndexFile(
        {{nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf({.folder = 9, .grid = 9})},
         {nexum::assets::CacheResultKind::CellField,
          map_test_cache::PathOf({.folder = folder, .grid = folder})}}));
    return files;
}

// The picture of the ground of the map 3, drawn here: the camera over this point of the map, in its unit, at
// 1,300, the water at 5 s, and every part of the ground.
[[nodiscard]] Image DrawnHere(OpenCache& cache, nexum::render::GpuDevice& device, float x, float y) {
    auto grounds = Taken(nexum::render::GroundStore::Create(device, mu::ground::kGroundRoom));
    auto meshes = Taken(nexum::render::MeshStore::Create(device, 1));
    auto textures = Taken(nexum::render::TextureStore::Create(device, 1));
    auto target = Taken(nexum::render::OffscreenTarget::Create(device, {.width = 1280, .height = 768}));
    mu::ground::GroundLoading loading(*cache.workers, &cache.vfs, grounds, cache.log);
    loading.Open({.folder = 3, .grid = 3});
    cache.PollUntil([&loading] {
        loading.Step();
        return loading.Asked().ground.has_value();
    });
    const mu::ground::LoadedGround& ground = *loading.Asked().ground;
    const nexum::gridrpg::AerialCamera camera(mu::ground::kCameraRules,
                                              DVec3{x, y, ground.heights.HeightAt({x, y})}, 1'300.0);
    constexpr nexum::gridrpg::ImageSize kImage{.width = 1280, .height = 768};
    nexum::render::SceneList scene({.r = 10, .g = 20, .b = 14, .a = 255});
    scene.SetViewProjection(nexum::core::Mat4{camera.Projection(kImage) * camera.View()});
    scene.SetGround({.textures = ground.textures,
                     .light = ground.lightOnGpu,
                     .movement = mu::ground::WaterMovementAt(nexum::time::Seconds{5.0})});
    for (const mu::ground::GroundPartOnGpu& part : ground.parts) {
        REQUIRE(scene.AddGroundPart(part.mesh).has_value());
    }
    REQUIRE(target.DrawScene(scene, meshes, textures, grounds).has_value());
    return Taken(target.ReadImage());
}

} // namespace

TEST_CASE("[0010-CA-20] the capture of the ground is the one of the first map of the cache, over the cell of "
          "--at or the middle of the map, and always the same") {
    const auto gpu = gpu_of_tests::OpenGpu();
    OpenCache cache(CacheOf(FilesOf(MapWithRivers()), 3));
    const auto capture = [&](std::optional<GridCell> at) {
        return Taken(CaptureGround(gpu->device, cache.vfs, at, cache.log));
    };
    const Image middle = capture(std::nullopt);
    CHECK(middle.Width() == 1280);
    CHECK(middle.Height() == 768);
    CHECK(middle == DrawnHere(cache, gpu->device, 3'000.0F, 2'500.0F));
    CHECK(middle == capture(std::nullopt));
    const Image corner = capture(GridCell{.x = 12, .y = 40});
    CHECK(corner == DrawnHere(cache, gpu->device, 1'250.0F, 4'050.0F));
    CHECK(corner != middle);
    // Past the edge of this map, the nearest cell.
    CHECK(capture(GridCell{.x = 255, .y = 0}) == DrawnHere(cache, gpu->device, 5'950.0F, 50.0F));
}

TEST_CASE("[0010-CA-20] a ground that cannot be captured says why") {
    const auto gpu = gpu_of_tests::OpenGpu();
    const auto reasonOf = [&gpu](std::vector<CacheFile> files) {
        OpenCache cache(std::move(files));
        const auto captured = CaptureGround(gpu->device, cache.vfs, std::nullopt, cache.log);
        REQUIRE_FALSE(captured.has_value());
        return captured.error().message;
    };
    CHECK(reasonOf({}) == "the list of the maps is not there: could not read cache.nxindex: the file "
                          "cache.nxindex does not exist");
    CHECK(
        reasonOf(CacheOf(Without(FilesOf(PlainMap(3, kSize)), GroundPath(3)), 3)) ==
        "the ground of the first map cannot be drawn: could not read the ground grid ground/world3.nxtiles: "
        "the file ground/world3.nxtiles does not exist");
    CHECK(reasonOf(CacheOf(FilesOf(PlainMap(8, kSize)), 8))
              .starts_with("the ground of the first map cannot be drawn: this map has a special ground"));
}
