// The loading of the ground of a map (Mu/Ground/GroundLoading.hpp, CA-19 of slice 10), with caches that the
// tests write (GroundTestCache.hpp): the map read on a worker without a frame waiting for it, and sent to the
// GPU a little in each frame, by a clock that the test moves; the picture of what was loaded, against the
// same map sent by hand; 50 maps in a row; another map asked for at every moment of a loading; each map that
// cannot be drawn, with the exact reason; the loading closed at every moment; and the light of the slopes,
// changed at every moment (CA-20). What is left on the GPU is what the store counts.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "GpuOfTests.hpp"
#include "GroundOfTests.hpp"
#include "GroundOnGpu.hpp"
#include "GroundTestCache.hpp"
#include "MapTestCache.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundLight.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundScene.hpp"
#include "Mu/Ground/GroundTextures.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

#if NEXUM_AUTHORING_ENABLED
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#endif

namespace {

using ground_of_tests::CameraOver;
using ground_of_tests::kMapSize;
using ground_of_tests::kPicture;
using ground_of_tests::LayersOfTests;
using ground_of_tests::MapOfTests;
using ground_of_tests::MapOnGpu;
using ground_of_tests::Taken;
using ground_test_cache::AttributeFile;
using ground_test_cache::CacheFile;
using ground_test_cache::FilesOf;
using ground_test_cache::GroundFile;
using ground_test_cache::GroundPath;
using ground_test_cache::HeightFile;
using ground_test_cache::HeightPath;
using ground_test_cache::ImageFile;
using ground_test_cache::LightFile;
using ground_test_cache::LightPath;
using ground_test_cache::MapOfCache;
using ground_test_cache::PlainMap;
using ground_test_cache::PlainTexture;
using ground_test_cache::With;
using ground_test_cache::Without;
using map_test_cache::OpenCache;
using mu::assets::AttributeGridNumbers;
using mu::ground::AskedGroundState;
using mu::ground::GroundLoading;
using mu::ground::kGroundRoom;
using mu::ground::LoadedGround;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::render::GroundCounts;
using nexum::render::GroundStore;
using nexum::time::Seconds;
using Lines = std::vector<std::string>;

constexpr GroundCounts kNothing{};
// 32 x 19 cells to draw, in 2 x 2 parts.
constexpr GridSize kSmall{.columns = 33, .rows = 20};
constexpr GroundCounts kSmallOnGpu{.meshes = 4, .textures = 1, .lights = 1};
// 48 x 35 cells to draw, in 3 x 3 parts, which go to the GPU by 4: with the textures and the light, 5 trips.
constexpr GridSize kNineParts{.columns = 49, .rows = 36};
constexpr GroundCounts kNineOnGpu{.meshes = 9, .textures = 1, .lights = 1};
// What is on the GPU after each trip of them.
constexpr std::array<GroundCounts, 5> kTrips{{{.meshes = 0, .textures = 1, .lights = 0},
                                              {.meshes = 0, .textures = 1, .lights = 1},
                                              {.meshes = 4, .textures = 1, .lights = 1},
                                              {.meshes = 8, .textures = 1, .lights = 1},
                                              kNineOnGpu}};

[[nodiscard]] AttributeGridNumbers MapOf(std::uint32_t folder) {
    return {.folder = folder, .grid = folder};
}

[[nodiscard]] std::string ReadyLine(std::uint32_t folder, const std::string& pieces) {
    return "the ground of world" + std::to_string(folder) + " is on the GPU, with " + pieces;
}

[[nodiscard]] std::string RefusedLine(std::uint32_t folder, const std::string& reason) {
    return "warning: the ground of world" + std::to_string(folder) + " is not drawn: " + reason;
}

// The files of several maps in one cache.
[[nodiscard]] std::vector<CacheFile> FilesOfAll(const std::vector<MapOfCache>& maps) {
    std::vector<CacheFile> all;
    for (const MapOfCache& map : maps) {
        std::ranges::move(FilesOf(map), std::back_inserter(all));
    }
    return all;
}

// A cache of the test, the store of the GPU and the loading between the two, with a clock that only the test
// moves: each time that the loading looks at it, `timeOfATrip` passed since the look before. So each trip to
// the GPU takes that long, whatever the computer takes.
struct Program {
    std::shared_ptr<gpu_of_tests::Gpu> gpu = gpu_of_tests::OpenGpu();
    GroundStore store;
    OpenCache cache;
    Seconds now{100.0};
    Seconds timeOfATrip{0.0};
    std::unique_ptr<GroundLoading> loading;

    explicit Program(std::vector<CacheFile> files, std::string_view held = {}, std::size_t workers = 1,
                     GroundCounts room = kGroundRoom)
        : store(Taken(GroundStore::Create(gpu->device, room))), cache(std::move(files), held, workers, 64),
          loading(std::make_unique<GroundLoading>(*cache.workers, &cache.vfs, store, cache.log, [this] {
              const Seconds time = now;
              now += timeOfATrip;
              return time;
          })) {}

    [[nodiscard]] AskedGroundState State() const { return loading->Asked().state; }

    void WaitForTheReading() const {
        cache.PollUntil([this] { return State() != AskedGroundState::Reading; });
    }

    // Frames until the map asked for last is there or refused.
    void Finish() const {
        WaitForTheReading();
        while (State() == AskedGroundState::Sending) {
            loading->Step();
        }
    }

    [[nodiscard]] Lines LogLines() const { return cache.Lines("ground"); }
};

// Whether the map is whole on the GPU, and nothing else is.
void CheckIsReady(const Program& program, std::uint32_t folder, GroundCounts pieces) {
    REQUIRE_MESSAGE(program.State() == AskedGroundState::Ready, program.loading->Asked().refusal);
    CHECK(program.loading->Asked().map == MapOf(folder));
    CHECK(program.loading->Asked().refusal.empty());
    REQUIRE(program.loading->Asked().ground.has_value());
    CHECK(program.loading->Asked().ground->parts.size() == pieces.meshes);
    CHECK(program.store.Count() == pieces);
}

// Whether the map is on its way: there is nothing to draw of it, nor of any other.
void CheckIsOnTheWay(const Program& program, std::uint32_t folder, AskedGroundState state) {
    CHECK(program.State() == state);
    CHECK(program.loading->Asked().map == MapOf(folder));
    CHECK_FALSE(program.loading->Asked().ground.has_value());
    CHECK(program.loading->Asked().refusal.empty());
}

// The map 1 of this cache cannot be drawn. Nothing of it stays on the GPU, and another map opens after it.
void CheckIsRefused(std::vector<CacheFile> files, const std::string& reason) {
    std::ranges::move(FilesOf(PlainMap(2, kSmall)), std::back_inserter(files));
    Program program(std::move(files));
    program.loading->Open(MapOf(1));
    program.Finish();
    CHECK(program.State() == AskedGroundState::Refused);
    CHECK(program.loading->Asked().map == MapOf(1));
    CHECK(program.loading->Asked().refusal == reason);
    CHECK_FALSE(program.loading->Asked().ground.has_value());
    CHECK(program.store.Count() == kNothing);

    program.loading->Open(MapOf(2));
    program.Finish();
    CheckIsReady(program, 2, kSmallOnGpu);
    CHECK(program.LogLines() == Lines{RefusedLine(1, reason), ReadyLine(2, "4 parts and 1 texture")});
}

[[nodiscard]] CacheFile Cut(CacheFile file) {
    file.bytes.pop_back();
    return file;
}

} // namespace

TEST_CASE(
    "[0010-CA-19] the ground of a map is read on a worker, without a frame waiting for it, and is there "
    "only when it is whole on the GPU") {
    MapOfCache map = PlainMap(1, kSmall);
    map.heights[kSmall.PlaceOf({.x = 3, .y = 2})] = 300.0F;
    // The light goes up from the last row of the image: the corner (5, 1) is in the last but one.
    map.light.At(5, 18) = {.r = 10, .g = 20, .b = 30, .a = 255};
    Program program(FilesOf(map), HeightPath(1));
    CHECK(program.State() == AskedGroundState::None);
    program.loading->Step();
    CHECK(program.State() == AskedGroundState::None);

    program.loading->Open(MapOf(1));
    program.cache.WaitForTheHeldReading();
    for (int frame = 0; frame < 5; ++frame) {
        CHECK(program.cache.workers->Poll() == 0);
        program.loading->Step();
        CheckIsOnTheWay(program, 1, AskedGroundState::Reading);
        CHECK(program.store.Count() == kNothing);
    }
    // The map that is being read is not read again.
    program.loading->Open(MapOf(1));
    program.cache.gate.open = true;
    program.WaitForTheReading();
    CheckIsOnTheWay(program, 1, AskedGroundState::Sending);
    CHECK(program.store.Count() == kNothing);
    // Nor is the one that is being sent, or that is there.
    program.loading->Open(MapOf(1));
    program.loading->Step();
    CheckIsReady(program, 1, kSmallOnGpu);
    program.loading->Open(MapOf(1));
    CheckIsReady(program, 1, kSmallOnGpu);

    // The grids, the light and the texture, once each, and none on the thread of the frames.
    CHECK(program.cache.gate.reads == 5);
    CHECK(program.cache.gate.readsOnThisThread == 0);
    CHECK(program.LogLines() == Lines{ReadyLine(1, "4 parts and 1 texture")});

    const LoadedGround& ground = *program.loading->Asked().ground;
    CHECK(ground.heights.CornerHeight({.x = 3, .y = 2}) == std::optional{300.0F});
    CHECK(ground.heights.CornerHeight({.x = 4, .y = 2}) == std::optional{165.0F});
    CHECK(ground.light.BaseAt({.x = 5, .y = 1}) == std::optional{nexum::core::Vec3{10.0F, 20.0F, 30.0F}});
    CHECK(ground.light.BaseAt({.x = 5, .y = 18}) == std::optional{nexum::core::Vec3{255.0F, 255.0F, 255.0F}});
    // The box of each part is around what it draws: the hill is in the first one.
    CHECK(ground.parts[0].box.least == nexum::core::Vec3{0.0F, 0.0F, 165.0F});
    CHECK(ground.parts[0].box.most == nexum::core::Vec3{1'600.0F, 1'600.0F, 300.0F});
    CHECK(ground.parts[3].box.least == nexum::core::Vec3{1'600.0F, 1'600.0F, 165.0F});
    CHECK(ground.parts[3].box.most == nexum::core::Vec3{3'200.0F, 1'900.0F, 165.0F});
}

TEST_CASE("[0010-CA-19] each frame sends until its 2 ms are spent, one trip at least, and leaves the rest") {
    CHECK(mu::ground::kGroundSendingBudget == Seconds{0.002});
#if NEXUM_AUTHORING_ENABLED
    // The same time as the loading of a model has.
    CHECK(mu::ground::kGroundSendingBudget == nexum::asset_loading::kSendingBudget);
#endif
    Program program(FilesOf(PlainMap(1, kNineParts)));
    const auto readAgain = [&program] {
        // Another map lets go of this one, so it is read again.
        program.loading->Open(MapOf(9));
        program.Finish();
        REQUIRE(program.State() == AskedGroundState::Refused);
        program.loading->Open(MapOf(1));
        program.WaitForTheReading();
        REQUIRE(program.State() == AskedGroundState::Sending);
        REQUIRE(program.store.Count() == kNothing);
    };
    const auto countAfterAFrame = [&program](Seconds budget) {
        program.loading->Step(budget);
        // Until the last piece is there, there is nothing to draw.
        const bool isWhole = program.store.Count() == kNineOnGpu;
        CHECK(program.State() == (isWhole ? AskedGroundState::Ready : AskedGroundState::Sending));
        CHECK(program.loading->Asked().ground.has_value() == isWhole);
        return program.store.Count();
    };
    constexpr Seconds kBudget = mu::ground::kGroundSendingBudget;

    // Trips of 0.6 ms: the fourth one goes past the 2 ms.
    readAgain();
    program.timeOfATrip = Seconds{0.0006};
    CHECK(countAfterAFrame(kBudget) == kTrips[3]);
    CHECK(countAfterAFrame(kBudget) == kTrips[4]);

    // Of 1.1 ms: two in each frame.
    readAgain();
    program.timeOfATrip = Seconds{0.0011};
    CHECK(countAfterAFrame(kBudget) == kTrips[1]);
    CHECK(countAfterAFrame(kBudget) == kTrips[3]);
    CHECK(countAfterAFrame(kBudget) == kTrips[4]);

    // A trip longer than the budget goes alone.
    readAgain();
    program.timeOfATrip = Seconds{0.005};
    for (const GroundCounts& trip : kTrips) {
        CHECK(countAfterAFrame(kBudget) == trip);
    }

    // Without any time, one trip still goes; and with trips that take none, all of them go.
    readAgain();
    program.timeOfATrip = Seconds{0.0};
    CHECK(countAfterAFrame(Seconds{0.0}) == kTrips[0]);
    CHECK(countAfterAFrame(kBudget) == kNineOnGpu);

    // Nothing more is sent after that.
    program.loading->Step();
    CheckIsReady(program, 1, kNineOnGpu);
}

TEST_CASE("[0010-CA-19] the picture of the ground that was loaded is the one of the same map sent by hand") {
    // Hills, a tower of the special height, a hole and six textures of the 30, two of which mix in each cell:
    // the water, one that the cache does not have, and one that the importer enlarged, whose image is black
    // beyond the original.
    MapOfTests heights(100.0F);
    LayersOfTests layers;
    std::vector<std::uint8_t> attributes(kMapSize.CellCount());
    constexpr std::array<std::uint8_t, 6> kUsed{0, 2, 3, 5, 7, 13};
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const GridCell cell{.x = x, .y = y};
            heights.SetHeight(cell, static_cast<float>((((x * 7) + (y * 5)) % 23) * 6));
            layers.SetTextures(cell, kUsed.at(static_cast<std::size_t>((x / 2) + (y / 3)) % 6),
                               (x + y) % 5 == 0 ? mu::ground::kNoUpperTexture
                                                : kUsed.at(static_cast<std::size_t>((x / 3) + y) % 6));
            layers.SetBlend(cell, static_cast<std::uint8_t>(((x * 60) + (y * 40)) % 256));
        }
    }
    const auto setAttribute = [&](GridCell cell, std::uint8_t value) {
        heights.SetAttribute(cell, value);
        attributes[kMapSize.PlaceOf(cell)] = value;
    };
    setAttribute({.x = 126, .y = 130}, mu::world::kSpecialHeight);
    setAttribute({.x = 131, .y = 126}, mu::world::kNoGround);

    // Each texel has a color of its own, and the images have several sizes.
    const auto image = [](std::uint32_t side, std::uint32_t original, std::uint32_t seed) {
        Image made(side, side, Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
        for (std::uint32_t y = 0; y < original; ++y) {
            for (std::uint32_t x = 0; x < original; ++x) {
                const std::uint32_t mixed = ((x * 37) + (y * 101) + (seed * 59)) % 200;
                made.At(x, y) = {.r = static_cast<std::uint8_t>(40 + mixed),
                                 .g = static_cast<std::uint8_t>(40 + ((mixed * 3) % 200)),
                                 .b = static_cast<std::uint8_t>(40 + ((mixed * 7) % 200)),
                                 .a = 255};
            }
        }
        return made;
    };
    MapOfCache map{.folder = 1,
                   .size = kMapSize,
                   .lower = {layers.View().lower.begin(), layers.View().lower.end()},
                   .upper = {layers.View().upper.begin(), layers.View().upper.end()},
                   .blend = {layers.View().blend.begin(), layers.View().blend.end()},
                   .attributes = attributes,
                   .heights = heights.Heights(),
                   .textures = {},
                   .light = Image(kMapSize.columns, kMapSize.rows)};
    // By their numbers, as the hand sends them: the ones that are not there are empty.
    std::vector<Image> images(14);
    std::vector<nexum::render::TextureSize> originals(14);
    const auto addTexture = [&](std::uint8_t number, std::uint32_t side, std::uint32_t original) {
        images[number] = image(side, original, number);
        originals[number] = {.width = original, .height = original};
        map.textures.push_back(
            {.number = number, .image = images[number], .original = {.width = original, .height = original}});
    };
    addTexture(0, 128, 128);
    addTexture(2, 32, 32);
    addTexture(5, 128, 128);
    addTexture(7, 64, 64);
    addTexture(13, 64, 32);
    // One that no cell uses, which would change the size of the pile.
    map.textures.push_back(PlainTexture(9, 256, {.r = 1, .g = 2, .b = 3, .a = 255}));

    std::vector<Rgba8> light(kMapSize.CellCount());
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const Rgba8 color{.r = static_cast<std::uint8_t>(130 + ((x * 11) % 120)),
                              .g = static_cast<std::uint8_t>(130 + ((y * 13) % 120)),
                              .b = static_cast<std::uint8_t>(130 + (((x + y) * 17) % 120)),
                              .a = 255};
            light[kMapSize.PlaceOf({.x = x, .y = y})] = color;
            map.light.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(255 - y)) = color;
        }
    }

    Program program(FilesOf(map));
    program.loading->Open(MapOf(1));
    program.Finish();
    // The largest map of the game fills the room of the store.
    CheckIsReady(program, 1, kGroundRoom);
    CHECK(program.LogLines() ==
          Lines{"warning: the ground of world1 has 1 texture that the cache does not have, drawn white: "
                "textures/world1/tileground02.jpg.ktx2",
                ReadyLine(1, "256 parts and 6 textures")});
    const LoadedGround& ground = *program.loading->Asked().ground;

    MapOnGpu byHand(heights, layers, attributes, images, light, originals);
    auto meshes = Taken(nexum::render::MeshStore::Create(program.gpu->device, 1));
    auto textures = Taken(nexum::render::TextureStore::Create(program.gpu->device, 1));
    auto target = Taken(nexum::render::OffscreenTarget::Create(
        program.gpu->device, {.width = kPicture.width, .height = kPicture.height}));
    const auto draw = [&](const nexum::gridrpg::AerialCamera& camera,
                          const nexum::render::GroundMovement& movement) {
        nexum::render::SceneList list(mu::ground::kBackground);
        const nexum::core::DMat4 matrix = camera.Projection(kPicture) * camera.View();
        const nexum::gridrpg::ViewVolume volume(matrix);
        list.SetViewProjection(nexum::core::Mat4{matrix});
        list.SetGround({.textures = ground.textures, .light = ground.lightOnGpu, .movement = movement});
        for (const mu::ground::GroundPartOnGpu& part : ground.parts) {
            if (volume.MaySee(part.box)) {
                REQUIRE(list.AddGroundPart(part.mesh).has_value());
            }
        }
        const auto drawn = target.DrawScene(list, meshes, textures, program.store);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        return Taken(target.ReadImage());
    };
    const auto movement = mu::ground::WaterMovementAt(Seconds{1.7});
    std::vector<Image> pictures;
    for (const GridCell place : {GridCell{.x = 128, .y = 128}, {.x = 3, .y = 5}, {.x = 250, .y = 249}}) {
        CAPTURE(place.x);
        const auto camera = CameraOver(ground.heights, place, 1'300.0);
        pictures.push_back(draw(camera, movement));
        CHECK(pictures.back() == byHand.Draw(camera, byHand.SeenBy(camera), movement));
    }
    // The three are of different places, so the picture says something.
    CHECK(pictures[0] != pictures[1]);
    CHECK(pictures[1] != pictures[2]);
}

TEST_CASE("[0010-CA-19] 50 maps in a row leave nothing behind on the GPU") {
    // Maps of 1 to 6 parts, each with other textures, one of which some of the maps do not have.
    std::vector<MapOfCache> maps;
    std::vector<GroundCounts> pieces;
    for (std::uint32_t folder = 1; maps.size() < 50; ++folder) {
        if (mu::ground::SpecialGroundOf(folder)) {
            continue;
        }
        const std::uint32_t number = static_cast<std::uint32_t>(maps.size());
        const GridSize size{.columns = static_cast<std::uint16_t>(10 + (16 * (number % 3))),
                            .rows = static_cast<std::uint16_t>(12 + (16 * (number % 2)))};
        MapOfCache map = PlainMap(folder, size);
        map.lower[0] = static_cast<std::uint8_t>(1 + (number % 29));
        if (number % 4 != 0) {
            map.textures.push_back(PlainTexture(map.lower[0], 8, {.r = 200, .g = 100, .b = 50, .a = 255}));
        }
        maps.push_back(std::move(map));
        pieces.push_back({.meshes = (1 + (number % 3)) * (1 + (number % 2)), .textures = 1, .lights = 1});
    }
    // Without room for anything of the map before: a piece left behind would stop the next one.
    constexpr GroundCounts kRoom{.meshes = 6, .textures = 1, .lights = 1};
    for (const std::size_t workers : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(workers);
        Program program(FilesOfAll(maps), {}, workers, kRoom);
        std::vector<nexum::render::GroundMeshHandle> before;
        for (std::size_t number = 0; number < maps.size(); ++number) {
            CAPTURE(number);
            program.loading->Open(MapOf(maps[number].folder));
            CHECK(program.store.Count() == kNothing);
            program.Finish();
            CheckIsReady(program, maps[number].folder, pieces[number]);
            for (const nexum::render::GroundMeshHandle mesh : before) {
                CHECK_FALSE(program.store.Release(mesh));
            }
            before.clear();
            for (const auto& part : program.loading->Asked().ground->parts) {
                before.push_back(part.mesh);
            }
        }
        // The same 50, each asked for in the frame after the one before, faster than any of them can be read:
        // some are left while they are read, and some, while they are sent.
        for (const MapOfCache& map : maps) {
            program.loading->Open(MapOf(map.folder));
            CHECK(program.store.Count() == kNothing);
            program.cache.workers->Poll();
            program.loading->Step(Seconds{0.0});
        }
        program.Finish();
        CheckIsReady(program, maps.back().folder, pieces.back());
        program.loading.reset();
        CHECK(program.store.Count() == kNothing);
    }
}

TEST_CASE("[0010-CA-19] another map asked for during a reading is the only one that arrives") {
    // One worker, which holds the first map; the others wait in the queue behind it.
    Program program(
        FilesOfAll({PlainMap(1, kSmall), PlainMap(2, kSmall), PlainMap(3, {.columns = 20, .rows = 5})}),
        GroundPath(1));
    program.loading->Open(MapOf(1));
    program.cache.WaitForTheHeldReading();
    program.loading->Open(MapOf(2));
    CheckIsOnTheWay(program, 2, AskedGroundState::Reading);
    program.loading->Open(MapOf(3));
    CheckIsOnTheWay(program, 3, AskedGroundState::Reading);

    program.cache.gate.open = true;
    program.Finish();
    CheckIsReady(program, 3, {.meshes = 2, .textures = 1, .lights = 1});
    CHECK(program.LogLines() == Lines{ReadyLine(3, "2 parts and 1 texture")});
    // Nobody waited for the second map any more when its turn came, so none of its files was read.
    CHECK(program.cache.gate.reads == 10);
}

TEST_CASE("[0010-CA-19] a map that arrives after the one asked for later does not take its place") {
    // Two workers: the first map is still being read when the second one is already on the GPU.
    Program program(FilesOfAll({PlainMap(1, kSmall), PlainMap(2, {.columns = 20, .rows = 5})}), LightPath(1),
                    2);
    constexpr GroundCounts kSecond{.meshes = 2, .textures = 1, .lights = 1};
    program.loading->Open(MapOf(1));
    program.cache.WaitForTheHeldReading();
    program.loading->Open(MapOf(2));
    program.Finish();
    CheckIsReady(program, 2, kSecond);

    program.cache.gate.open = true;
    program.cache.CompleteJobs(1);
    program.loading->Step();
    CheckIsReady(program, 2, kSecond);
    CHECK(program.LogLines() == Lines{ReadyLine(2, "2 parts and 1 texture")});
}

TEST_CASE("[0010-CA-19] another map asked for while the first one is sent takes what was sent away at once") {
    Program program(FilesOfAll({PlainMap(1, kNineParts), PlainMap(2, {.columns = 20, .rows = 5})}));
    // After each trip but the last one.
    for (std::size_t trips = 1; trips < kTrips.size(); ++trips) {
        CAPTURE(trips);
        program.loading->Open(MapOf(1));
        program.WaitForTheReading();
        for (std::size_t frame = 0; frame < trips; ++frame) {
            program.loading->Step(Seconds{0.0});
        }
        CheckIsOnTheWay(program, 1, AskedGroundState::Sending);
        CHECK(program.store.Count() == kTrips.at(trips - 1));
        program.loading->Open(MapOf(2));
        CheckIsOnTheWay(program, 2, AskedGroundState::Reading);
        CHECK(program.store.Count() == kNothing);
        program.Finish();
        CheckIsReady(program, 2, {.meshes = 2, .textures = 1, .lights = 1});
    }
}

TEST_CASE("[0010-CA-19] a map with a file that is missing says which one") {
    const std::vector<CacheFile> files = FilesOf(PlainMap(1, kSmall));
    const auto reasonWithout = [](const std::string& what, const std::string& path) {
        return "could not read the " + what + " " + path + ": the file " + path + " does not exist";
    };
    CheckIsRefused(Without(files, "ground/world1.nxtiles"),
                   reasonWithout("ground grid", "ground/world1.nxtiles"));
    CheckIsRefused(Without(files, "attributes/world1/terrain1.nxcells"),
                   reasonWithout("attribute grid", "attributes/world1/terrain1.nxcells"));
    CheckIsRefused(Without(files, "heights/world1/terrainheight.nxheight"),
                   reasonWithout("height grid", "heights/world1/terrainheight.nxheight"));
    CheckIsRefused(Without(files, "textures/world1/terrainlight.jpg.ktx2"),
                   reasonWithout("light", "textures/world1/terrainlight.jpg.ktx2"));
}

TEST_CASE("[0010-CA-19] a map with a file that is cut or too large says which one, and why") {
    const MapOfCache map = PlainMap(1, kSmall);
    const std::vector<CacheFile> files = FilesOf(map);
    CheckIsRefused(
        With(files, Cut(GroundFile(map))),
        "the ground grid ground/world1.nxtiles is not valid: the data is cut in the blend: 660 bytes "
        "from byte 1372, but the data ends at byte 2031");
    CheckIsRefused(
        With(files, Cut(AttributeFile(map, 1))),
        "the attribute grid attributes/world1/terrain1.nxcells is not valid: the data is cut in the "
        "cells: 660 bytes from byte 52, but the data ends at byte 711");
    CheckIsRefused(
        With(files, Cut(HeightFile(map))),
        "the height grid heights/world1/terrainheight.nxheight is not valid: the data is cut in the "
        "heights: 660 items of 4 bytes from byte 52, but the data ends at byte 2691");
    CheckIsRefused(With(files, Cut(LightFile(map))),
                   "the light textures/world1/terrainlight.jpg.ktx2 is not valid: the data is cut in the "
                   "pixels: 2640 bytes from byte 316, but the data ends at byte 2955");
    CheckIsRefused(With(files, Cut(ground_test_cache::TextureFile(map, map.textures[0]))),
                   "the texture textures/world1/tilegrass01.jpg.ktx2 is not valid: the data is cut in the "
                   "pixels: 64 bytes from byte 316, but the data ends at byte 379");
    // Past the largest file of a grid of the format, and past the largest image of a ground.
    CacheFile large = GroundFile(map);
    large.bytes.resize(nexum::assets::kTileFieldHeaderSize + (std::size_t{4096} * 4096 * 3) + 1);
    CheckIsRefused(With(files, std::move(large)),
                   "could not read the ground grid ground/world1.nxtiles: the test file is larger than the "
                   "limit");
    CacheFile largeImage = ground_test_cache::TextureFile(map, map.textures[0]);
    largeImage.bytes.resize(316 + (std::size_t{1024} * 1024 * 4) + 1);
    CheckIsRefused(With(files, std::move(largeImage)),
                   "could not read the texture textures/world1/tilegrass01.jpg.ktx2: the test file is larger "
                   "than the limit");
}

TEST_CASE("[0010-CA-19] a map whose files have different sizes says which one, and the two sizes") {
    const MapOfCache map = PlainMap(1, kSmall);
    const MapOfCache other = PlainMap(1, {.columns = 32, .rows = 21});
    const std::vector<CacheFile> files = FilesOf(map);
    CheckIsRefused(With(files, AttributeFile(other, 1)),
                   "the attribute grid attributes/world1/terrain1.nxcells has 32 x 21 cells, and the ground "
                   "grid ground/world1.nxtiles has 33 x 20");
    CheckIsRefused(With(files, HeightFile(other)),
                   "the height grid heights/world1/terrainheight.nxheight has 32 x 21 cells, and the ground "
                   "grid ground/world1.nxtiles has 33 x 20");
    CheckIsRefused(With(files, LightFile(other)),
                   "the light textures/world1/terrainlight.jpg.ktx2 is not of this map: the image of the "
                   "light has 32 x 21 pixels, and the map has 33 x 20 corners");
    // An image of the size of the map that was smaller in its file.
    CheckIsRefused(With(files, ImageFile(LightPath(1), map.light, {.width = 33, .height = 19})),
                   "the light textures/world1/terrainlight.jpg.ktx2 is not of this map: its original image "
                   "has 33 x 19 pixels, and the map has 33 x 20 corners");
    CheckIsRefused(With(files, ImageFile(LightPath(1), map.light, {.width = 32, .height = 20})),
                   "the light textures/world1/terrainlight.jpg.ktx2 is not of this map: its original image "
                   "has 32 x 20 pixels, and the map has 33 x 20 corners");
    // A map larger than any of the game, on each side.
    CheckIsRefused(FilesOf(PlainMap(1, {.columns = 257, .rows = 2})),
                   "the ground grid ground/world1.nxtiles has 257 x 2 cells, and a map has at most 256 x "
                   "256");
    CheckIsRefused(FilesOf(PlainMap(1, {.columns = 2, .rows = 257})),
                   "the ground grid ground/world1.nxtiles has 2 x 257 cells, and a map has at most 256 x "
                   "256");
}

TEST_CASE("[0010-CA-19] a map with a texture that no ground can have says which one, and why") {
    MapOfCache map = PlainMap(1, kSmall);
    const auto withTexture = [&map](std::uint32_t width, std::uint32_t height) {
        map.textures = {
            {.number = 0, .image = Image(width, height), .original = {.width = width, .height = height}}};
        return FilesOf(map);
    };
    const std::string rule = " pixels, and each side of a texture of the ground is a power of 2, up to 1024";
    CheckIsRefused(withTexture(48, 64),
                   "the texture textures/world1/tilegrass01.jpg.ktx2 has 48 x 64" + rule);
    CheckIsRefused(withTexture(64, 48),
                   "the texture textures/world1/tilegrass01.jpg.ktx2 has 64 x 48" + rule);
    CheckIsRefused(withTexture(2'048, 16),
                   "the texture textures/world1/tilegrass01.jpg.ktx2 has 2048 x 16" + rule);
    CheckIsRefused(withTexture(16, 2'048),
                   "the texture textures/world1/tilegrass01.jpg.ktx2 has 16 x 2048" + rule);

    map = PlainMap(1, kSmall);
    map.lower[kSmall.PlaceOf({.x = 7, .y = 3})] = 30;
    CheckIsRefused(FilesOf(map),
                   "the ground grid ground/world1.nxtiles cannot be drawn: the cell (7, 3) of the ground has "
                   "the texture 30, and the game has only 30 of them, from 0");
}

TEST_CASE("[0010-CA-19] a texture that is missing leaves the map open, and a map may have nothing to draw") {
    MapOfCache map = PlainMap(1, kSmall);
    map.lower[0] = 29;
    map.lower[1] = 6;
    map.textures.clear();
    // The second map has no cell with ground, and no light but its own.
    MapOfCache empty = PlainMap(2, {.columns = 5, .rows = 4});
    empty.attributes.assign(empty.size.CellCount(), mu::world::kNoGround);
    Program program(FilesOfAll({map, empty}));
    program.loading->Open(MapOf(1));
    program.Finish();
    CheckIsReady(program, 1, kSmallOnGpu);
    program.loading->Open(MapOf(2));
    program.Finish();
    CheckIsReady(program, 2, {.meshes = 0, .textures = 1, .lights = 1});
    CHECK(program.LogLines() ==
          Lines{"warning: the ground of world1 has 3 textures that the cache does not have, drawn white: "
                "textures/world1/tilegrass01.jpg.ktx2, textures/world1/tilewood01.jpg.ktx2, "
                "textures/world1/exttile16.jpg.ktx2",
                ReadyLine(1, "4 parts and 3 textures"), ReadyLine(2, "0 parts and 1 texture")});
}

TEST_CASE("[0010-CA-19] the grid of the attributes is the one that was asked for") {
    MapOfCache map = PlainMap(1, kSmall);
    std::vector<CacheFile> files = FilesOf(map);
    // Another grid of the same map, as the one of an event, in which a whole part has no ground.
    for (std::int32_t y = 0; y < 16; ++y) {
        for (std::int32_t x = 0; x < 16; ++x) {
            map.attributes[kSmall.PlaceOf({.x = x, .y = y})] = mu::world::kNoGround;
        }
    }
    files.push_back(AttributeFile(map, 12));
    Program program(std::move(files));
    program.loading->Open(MapOf(1));
    program.Finish();
    CheckIsReady(program, 1, kSmallOnGpu);
    program.loading->Open({.folder = 1, .grid = 12});
    program.Finish();
    REQUIRE(program.State() == AskedGroundState::Ready);
    CHECK(program.loading->Asked().map == AttributeGridNumbers{.folder = 1, .grid = 12});
    CHECK(program.store.Count() == GroundCounts{.meshes = 3, .textures = 1, .lights = 1});
}

TEST_CASE("[0010-CA-19] a map with a special ground says why at once, and lets go of the map before") {
    std::vector<MapOfCache> maps{PlainMap(1, kSmall), PlainMap(8, kSmall)};
    Program program(FilesOfAll(maps));
    program.loading->Open(MapOf(1));
    program.Finish();
    CheckIsReady(program, 1, kSmallOnGpu);
    const int reads = program.cache.gate.reads;

    program.loading->Open(MapOf(8));
    const std::string reason =
        "this map has a special ground, which is not drawn in 3D yet: its water is 32 images that take turns";
    CHECK(program.State() == AskedGroundState::Refused);
    CHECK(program.loading->Asked().refusal == reason);
    CHECK_FALSE(program.loading->Asked().ground.has_value());
    CHECK(program.store.Count() == kNothing);
    // Its files are there, and nobody reads them.
    program.cache.workers->Stop();
    CHECK(program.cache.workers->Poll() == 0);
    CHECK(program.cache.gate.reads == reads);
    CHECK(program.LogLines() == Lines{ReadyLine(1, "4 parts and 1 texture"), RefusedLine(8, reason)});
}

TEST_CASE("[0010-CA-19] without a cache, or with workers that refuse the reading, the map says why at once") {
    Program program(FilesOf(PlainMap(1, kSmall)));
    GroundLoading none(*program.cache.workers, nullptr, program.store, program.cache.log);
    none.Open(MapOf(1));
    CHECK(none.Asked().state == AskedGroundState::Refused);
    CHECK(none.Asked().refusal == "no cache is open");

    program.cache.workers->RequestStop();
    program.loading->Open(MapOf(1));
    CHECK(program.State() == AskedGroundState::Refused);
    CHECK(program.loading->Asked().refusal ==
          "could not start reading it: the job system is stopping and starts no new job");
}

TEST_CASE("[0010-CA-19] a map that was refused is read again when it is asked for again") {
    Program program(Without(FilesOf(PlainMap(1, kSmall)), HeightPath(1)));
    for (int time = 1; time <= 2; ++time) {
        program.loading->Open(MapOf(1));
        CheckIsOnTheWay(program, 1, AskedGroundState::Reading);
        program.Finish();
        CHECK(program.State() == AskedGroundState::Refused);
        // The grid of the ground and the one of the attributes, each time.
        CHECK(program.cache.gate.reads == 2 * time);
    }
}

TEST_CASE("[0010-CA-19] a piece that the GPU refuses takes away the ones that were sent before it") {
    const std::vector<CacheFile> files = FilesOf(PlainMap(1, kNineParts));
    const auto refuse = [](Program& program, const std::string& reason, GroundCounts left) {
        program.loading->Open(MapOf(1));
        program.Finish();
        CHECK(program.State() == AskedGroundState::Refused);
        CHECK(program.loading->Asked().refusal == reason);
        CHECK_FALSE(program.loading->Asked().ground.has_value());
        CHECK(program.store.Count() == left);
        CHECK(program.LogLines() == Lines{RefusedLine(1, reason)});
    };
    {
        // The first 4 parts have room, and the next 4 do not.
        Program program(files, {}, 1, {.meshes = 6, .textures = 1, .lights = 1});
        refuse(program,
               "could not send its parts 5 to 8, of 9, to the GPU: the ground store is full (6 meshes)",
               kNothing);
    }
    {
        // The light of somebody else takes the only place.
        Program program(files);
        const std::vector<Rgba8> color(1);
        REQUIRE(program.store.UploadLight({.columns = 1, .rows = 1}, color).has_value());
        refuse(program, "could not send its light to the GPU: the ground store is full (1 lights)",
               {.meshes = 0, .textures = 0, .lights = 1});
    }
    {
        Program program(files);
        const std::vector<Image> image(1);
        REQUIRE(program.store.UploadTextures(Taken(nexum::render::TextureStack::Create(image))).has_value());
        refuse(program, "could not send its textures to the GPU: the ground store is full (1 stacks)",
               {.meshes = 0, .textures = 1, .lights = 0});
    }
}

TEST_CASE("[0010-CA-19] the loading closed in the middle leaves nothing behind on the GPU") {
    const std::vector<CacheFile> files = FilesOfAll({PlainMap(1, kNineParts), PlainMap(2, kSmall)});
    SUBCASE("while a map is read and another one waits") {
        Program program(files, GroundPath(1));
        program.loading->Open(MapOf(1));
        program.cache.WaitForTheHeldReading();
        program.loading->Open(MapOf(2));
        program.loading.reset();
        program.cache.gate.open = true;
        program.cache.CompleteJobs(2);
        CHECK(program.LogLines().empty());
        CHECK(program.store.Count() == kNothing);
        // The one in the queue was not even read.
        CHECK(program.cache.gate.reads == 5);
    }
    SUBCASE("with a map that was read, and not delivered") {
        Program program(files);
        program.loading->Open(MapOf(1));
        // It waits for the reading to end, without completing it.
        while (program.cache.gate.reads == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        program.cache.workers->Stop();
        CheckIsOnTheWay(program, 1, AskedGroundState::Reading);
        program.loading.reset();
        CHECK(program.cache.workers->Poll() == 1);
        CHECK(program.LogLines().empty());
        CHECK(program.store.Count() == kNothing);
    }
    SUBCASE("while a map is sent") {
        // After each trip but the last one.
        for (std::size_t trips = 1; trips < kTrips.size(); ++trips) {
            CAPTURE(trips);
            Program program(files);
            program.loading->Open(MapOf(1));
            program.WaitForTheReading();
            for (std::size_t frame = 0; frame < trips; ++frame) {
                program.loading->Step(Seconds{0.0});
            }
            CHECK(program.State() == AskedGroundState::Sending);
            CHECK(program.store.Count() == kTrips.at(trips - 1));
            program.loading.reset();
            CHECK(program.store.Count() == kNothing);
        }
    }
    SUBCASE("with the map there") {
        Program program(files);
        program.loading->Open(MapOf(1));
        program.Finish();
        CheckIsReady(program, 1, kNineOnGpu);
        program.loading.reset();
        CHECK(program.store.Count() == kNothing);
    }
    SUBCASE("the whole program, in its order: the loading, the workers and then the cache") {
        Program program(files, GroundPath(1));
        program.loading->Open(MapOf(1));
        program.cache.WaitForTheHeldReading();
        program.loading->Open(MapOf(2));
        program.cache.gate.open = true;
        program.loading.reset();
        program.cache.workers.reset();
        CHECK(program.LogLines().empty());
        CHECK(program.store.Count() == kNothing);
    }
}

namespace {

// A map of nine parts that goes up by one for one along +X, all of one texture, with the whole light. With
// the choice of 2021, each corner keeps half of the light: the way up from the slope, (-0.7071, 0, 0.7071),
// times the sun, (0.5, -0.5, 0.5), is 0, and the rule adds 0.5.
[[nodiscard]] MapOfCache SlopeMap(std::uint32_t folder) {
    MapOfCache map = PlainMap(folder, kNineParts);
    for (std::int32_t y = 0; y < kNineParts.rows; ++y) {
        for (std::int32_t x = 0; x < kNineParts.columns; ++x) {
            map.heights[kNineParts.PlaceOf({.x = x, .y = y})] = 100.0F * static_cast<float>(x);
        }
    }
    return map;
}

// The color of the ground in the middle of the picture, with the camera over the middle of the map.
[[nodiscard]] Rgba8 ColorOnGpu(const Program& program) {
    REQUIRE(program.loading->Asked().ground.has_value());
    const LoadedGround& ground = *program.loading->Asked().ground;
    auto meshes = Taken(nexum::render::MeshStore::Create(program.gpu->device, 1));
    auto textures = Taken(nexum::render::TextureStore::Create(program.gpu->device, 1));
    auto target = Taken(nexum::render::OffscreenTarget::Create(
        program.gpu->device, {.width = kPicture.width, .height = kPicture.height}));
    const auto camera = CameraOver(ground.heights, {.x = 24, .y = 18}, 1'300.0);
    nexum::render::SceneList list(mu::ground::kBackground);
    mu::ground::ShowGround(ground, camera.Projection(kPicture) * camera.View(), {}, list);
    REQUIRE(target.DrawScene(list, meshes, textures, program.store).has_value());
    return Taken(target.ReadImage()).At(kPicture.width / 2, kPicture.height / 2);
}

[[nodiscard]] bool IsNear(Rgba8 one, Rgba8 other) {
    const auto near = [](int left, int right) { return left - right <= 1 && right - left <= 1; };
    return near(one.r, other.r) && near(one.g, other.g) && near(one.b, other.b);
}

} // namespace

TEST_CASE(
    "[0010-CA-20] the light of the slopes changes at any moment of a loading, only on the GPU, and stays "
    "for the next map") {
    using mu::ground::SlopeLight;
    constexpr Rgba8 kWhole{.r = 90, .g = 160, .b = 70, .a = 255};
    constexpr Rgba8 kHalf{.r = 45, .g = 80, .b = 35, .a = 255};
    Program program(FilesOfAll({SlopeMap(1), SlopeMap(2)}), GroundPath(1));
    CHECK(program.loading->Slopes() == SlopeLight::MuMain);

    // While the worker reads the map, which began with the other choice.
    program.loading->Open(MapOf(1));
    program.cache.WaitForTheHeldReading();
    program.loading->UseSlopes(SlopeLight::Source2021);
    CheckIsOnTheWay(program, 1, AskedGroundState::Reading);
    program.cache.gate.open = true;
    program.Finish();
    CheckIsReady(program, 1, kNineOnGpu);
    CHECK(IsNear(ColorOnGpu(program), kHalf));
    CHECK(program.loading->Asked().ground->light.BaseAt({.x = 24, .y = 18}) ==
          std::optional{nexum::core::Vec3{127.5F, 127.5F, 127.5F}});

    // With the ground there, back and forth. The pieces on the GPU are the same ones, and nothing is read.
    const int reads = program.cache.gate.reads;
    const auto lightBefore = program.loading->Asked().ground->lightOnGpu;
    program.loading->UseSlopes(SlopeLight::MuMain);
    CHECK(IsNear(ColorOnGpu(program), kWhole));
    program.loading->UseSlopes(SlopeLight::Source2021);
    CHECK(program.loading->Slopes() == SlopeLight::Source2021);
    CHECK(IsNear(ColorOnGpu(program), kHalf));
    CheckIsReady(program, 1, kNineOnGpu);
    CHECK(program.loading->Asked().ground->lightOnGpu == lightBefore);
    CHECK(program.cache.gate.reads == reads);

    // The next maps come with the choice, and after each trip of one, the other choice takes its place.
    for (std::size_t trips = 0; trips < kTrips.size(); ++trips) {
        CAPTURE(trips);
        const std::uint32_t folder = trips % 2 == 0 ? 2 : 1;
        program.loading->UseSlopes(SlopeLight::Source2021);
        program.loading->Open(MapOf(folder));
        program.WaitForTheReading();
        for (std::size_t frame = 0; frame < trips; ++frame) {
            program.loading->Step(Seconds{0.0});
        }
        CHECK(program.State() == AskedGroundState::Sending);
        program.loading->UseSlopes(SlopeLight::MuMain);
        CHECK(program.State() == AskedGroundState::Sending);
        program.Finish();
        CheckIsReady(program, folder, kNineOnGpu);
        CHECK(IsNear(ColorOnGpu(program), kWhole));
    }
    program.loading->UseSlopes(SlopeLight::Source2021);
    program.loading->Open(MapOf(1));
    program.Finish();
    CHECK(IsNear(ColorOnGpu(program), kHalf));
}

#if NEXUM_AUTHORING_ENABLED
TEST_CASE("[0010-CA-19] a map without a ground to draw still opens in the map seen from above") {
    std::vector<CacheFile> files = Without(FilesOf(PlainMap(1, kSmall)), GroundPath(1));
    std::ranges::move(FilesOf(PlainMap(8, kSmall)), std::back_inserter(files));
    const MapOfCache third = PlainMap(3, kSmall);
    std::ranges::move(With(FilesOf(third), Cut(LightFile(third))), std::back_inserter(files));
    Program program(std::move(files));
    mu::maptool::MapOpening fromAbove(*program.cache.workers, &program.cache.vfs, program.cache.log);
    for (const std::uint32_t folder : {1U, 8U, 3U}) {
        CAPTURE(folder);
        program.loading->Open(MapOf(folder));
        fromAbove.Open(MapOf(folder));
        program.Finish();
        program.cache.PollUntil(
            [&fromAbove] { return fromAbove.Asked().state != mu::maptool::AskedMapState::Reading; });
        CHECK(program.State() == AskedGroundState::Refused);
        CHECK(fromAbove.Asked().state == mu::maptool::AskedMapState::Open);
        CHECK(fromAbove.Asked().numbers == MapOf(folder));
    }
}
#endif
