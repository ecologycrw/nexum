// The loading of a model in two phases (CA-08 of slice 4): the files read and checked on a worker and sent to
// the GPU on the main thread, within a budget of time per frame; a reading delayed by 2 seconds that stops no
// frame; the checkerboard for a texture that is not in the cache; and the cut and invalid files refused with
// their names and the reasons, without stopping the program. And CA-09 of slice 10: the same, from a folder
// of the disk.
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Nexum/AssetLoading/FolderSource.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace {

namespace asset_loading = nexum::asset_loading;
namespace assets = nexum::assets;
namespace core = nexum::core;
namespace jobs = nexum::jobs;
namespace platform = nexum::platform;
namespace render = nexum::render;
namespace time = nexum::time;

using asset_loading::LoadedModel;
using asset_loading::LoadState;
using asset_loading::ModelLoader;
using asset_loading::ModelRequest;
using assets::Model;
using assets::ModelBone;
using assets::ModelMaterial;
using assets::ModelMesh;
using assets::ModelVertex;
using Bytes = std::vector<std::byte>;

// Longer than any test waits for a worker that works.
constexpr time::Seconds kPatience{60.0};
// A budget that no test spends: everything is sent in one call.
constexpr time::Seconds kNoLimit{3600.0};

// A source of the test with its files in memory. The reading of the files named `slow` waits 2 seconds. It
// notes the thread of each reading.
class MemorySource final : public assets::VfsSource {
public:
    struct File {
        std::string name;
        Bytes bytes;
    };

    explicit MemorySource(std::vector<File> files, std::vector<std::string> slow = {})
        : m_files(std::move(files)), m_slow(std::move(slow)) {
        for (const File& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] core::Result<Bytes> Read(std::size_t index, std::size_t limit) const override {
        {
            const std::scoped_lock lock(m_mutex);
            m_readers.push_back(std::this_thread::get_id());
        }
        const File& file = m_files.at(index);
        for (const std::string& slow : m_slow) {
            if (slow == file.name) {
                std::this_thread::sleep_for(std::chrono::seconds(2));
            }
        }
        if (file.bytes.size() > limit) {
            return core::MakeError("the test file is larger than the limit");
        }
        return file.bytes;
    }

    [[nodiscard]] std::vector<std::thread::id> Readers() const {
        const std::scoped_lock lock(m_mutex);
        return m_readers;
    }

private:
    std::vector<File> m_files;
    std::vector<std::string> m_names;
    std::vector<std::string> m_slow;
    mutable std::mutex m_mutex;
    mutable std::vector<std::thread::id> m_readers;
};

[[nodiscard]] ModelVertex Vertex(float x, float y, std::uint16_t bone) {
    return ModelVertex{.position = core::Vec3{x, y, 0.0F},
                       .normal = core::Vec3{0.0F, 0.0F, 1.0F},
                       .uv = core::Vec2{x, y},
                       .positionBone = bone,
                       .normalBone = bone};
}

[[nodiscard]] ModelMesh Triangle(std::uint16_t material, std::uint16_t bone) {
    ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Vertex(0.0F, 0.0F, bone), Vertex(1.0F, 0.0F, bone), Vertex(0.0F, 1.0F, bone)};
    mesh.indices = {0, 1, 2};
    return mesh;
}

// Two bones and a material for each texture name, in order. A triangle for each material, the first on the
// root and the others on the arm, and then a mesh with nothing to draw, on the first material.
[[nodiscard]] Model ModelWith(const std::vector<std::string>& textures) {
    Model model;
    model.conversionVersion = 1;
    model.source = core::Sha256Of(std::as_bytes(std::span(std::string_view("model"))));
    model.bones = {ModelBone{.name = "root", .parent = -1, .empty = false},
                   ModelBone{.name = "arm", .parent = 0, .empty = false}};
    for (std::size_t index = 0; index < textures.size(); ++index) {
        model.materials.push_back(ModelMaterial{.texture = textures[index], .tags = 0});
        model.meshes.push_back(Triangle(static_cast<std::uint16_t>(index), index == 0 ? 0 : 1));
    }
    model.meshes.push_back(ModelMesh{});
    return model;
}

[[nodiscard]] Bytes BytesOf(const Model& model) {
    auto bytes = assets::WriteModel(model);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

[[nodiscard]] Bytes TextureBytes(std::uint32_t width, std::uint32_t height, bool alpha) {
    const assets::Texture texture{
        .image = core::Image(width, height, core::Rgba8{.r = 10, .g = 20, .b = 30, .a = 40}),
        .original = assets::TextureSize{.width = width, .height = height},
        .logical = assets::TextureSize{.width = width, .height = height},
        .hasAlpha = alpha,
        .hasHoles = alpha,
        .conversionVersion = 1,
        .source = core::Sha256Of(std::as_bytes(std::span(std::string_view("texture"))))};
    auto bytes = assets::WriteTexture(texture);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

[[nodiscard]] Bytes Cut(Bytes bytes) {
    bytes.resize(bytes.size() / 2);
    return bytes;
}

// Writes the bytes as the whole file with the C++ library, outside the code under test, making its folders.
void WriteFile(const std::filesystem::path& file, const Bytes& bytes) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream output(file, std::ios::binary);
    for (const std::byte unit : bytes) {
        output.put(static_cast<char>(unit));
    }
    output.flush();
    REQUIRE(output.good());
}

// Each texture is looked for in "first/" and then in "second/", with the ending of the cache.
[[nodiscard]] std::vector<std::string> TwoFolders(std::string_view texture) {
    return {"first/" + std::string(texture) + ".ktx2", "second/" + std::string(texture) + ".ktx2"};
}

// Everything a loader needs, destroyed in the right order: the loader, then the workers, then the VFS that
// they read, then the stores, then the device.
struct Setup {
    platform::VideoSystem video;
    render::GpuDevice device;
    render::MeshStore meshes;
    render::TextureStore textures;
    assets::Vfs vfs;
    MemorySource* source = nullptr;
    std::unique_ptr<jobs::JobSystem> workers;
    std::unique_ptr<ModelLoader> loader;
};

[[nodiscard]] std::unique_ptr<Setup> MakeSetup(std::vector<MemorySource::File> files,
                                               std::vector<std::string> slow = {},
                                               std::uint32_t meshRoom = 8) {
    auto video = platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = render::GpuDevice::Create(*video, render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto meshes = render::MeshStore::Create(*device, meshRoom);
    REQUIRE(meshes.has_value());
    auto textures = render::TextureStore::Create(*device, 8);
    REQUIRE(textures.has_value());
    auto setup = std::make_unique<Setup>(Setup{.video = std::move(*video),
                                               .device = std::move(*device),
                                               .meshes = std::move(*meshes),
                                               .textures = std::move(*textures),
                                               .vfs = assets::Vfs(),
                                               .source = nullptr,
                                               .workers = nullptr,
                                               .loader = nullptr});
    auto source = std::make_unique<MemorySource>(std::move(files), std::move(slow));
    setup->source = source.get();
    const auto mounted = setup->vfs.Mount(std::move(source), 0);
    REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
    auto workers = jobs::JobSystem::Start(jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));
    setup->workers = std::move(*workers);
    setup->loader =
        std::make_unique<ModelLoader>(*setup->workers, setup->vfs, setup->meshes, setup->textures);
    return setup;
}

// Polls the workers and moves the loading on, frame after frame, until the reading ends.
LoadState WaitForTheReading(Setup& setup, time::Seconds budget) {
    const time::MonotonicClock clock;
    LoadState state = LoadState::Reading;
    while (state == LoadState::Reading && clock.Elapsed() < kPatience) {
        setup.workers->Poll();
        state = setup.loader->Step(budget);
        if (state == LoadState::Reading) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    return state;
}

// Loads the model to the end and gives the result.
[[nodiscard]] core::Result<LoadedModel> Load(Setup& setup, std::string model) {
    const auto started =
        setup.loader->Start(ModelRequest{.model = std::move(model), .textureNames = TwoFolders});
    REQUIRE_MESSAGE(started.has_value(), (started ? "" : started.error().message));
    LoadState state = WaitForTheReading(setup, kNoLimit);
    while (state == LoadState::Sending) {
        state = setup.loader->Step(kNoLimit);
    }
    REQUIRE(state == LoadState::Done);
    return setup.loader->Take();
}

[[nodiscard]] std::string ReasonOf(const core::Result<LoadedModel>& loaded) {
    REQUIRE_FALSE(loaded.has_value());
    return loaded.error().message;
}

} // namespace

TEST_CASE("[0004-CA-08] a model and its textures are read on a worker and reach the GPU on the main thread") {
    const Model model = ModelWith({"rock.jpg", "rock.jpg", "gone.jpg"});
    auto setup = MakeSetup({{.name = "models/rock.nxmodel", .bytes = BytesOf(model)},
                            {.name = "second/rock.jpg.ktx2", .bytes = TextureBytes(8, 4, true)}});

    auto loaded = Load(*setup, "models/rock.nxmodel");
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? "" : loaded.error().message));

    // The two files were read, and neither on the main thread.
    const std::vector<std::thread::id> readers = setup->source->Readers();
    REQUIRE(readers.size() == 2);
    for (const std::thread::id reader : readers) {
        CHECK(reader != std::this_thread::get_id());
    }

    CHECK(loaded->name == "models/rock.nxmodel");
    CHECK(loaded->model == model);

    // Three triangles on the GPU, and the mesh with nothing to draw left out.
    REQUIRE(loaded->meshes.size() == 4);
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->meshes.BoneCountOf(loaded->meshes[0]) == 1U);
    CHECK(setup->meshes.BoneCountOf(loaded->meshes[1]) == 2U);
    CHECK(setup->meshes.BoneCountOf(loaded->meshes[2]) == 2U);
    CHECK(loaded->meshes[3] == render::MeshHandle{});

    // The texture of the first two materials was found in the second folder and sent once.
    REQUIRE(loaded->materials.size() == 3);
    REQUIRE(loaded->textures.size() == 1);
    for (std::size_t index = 0; index < 2; ++index) {
        CAPTURE(index);
        const asset_loading::MaterialTexture& material = loaded->materials[index];
        CHECK(material.texture == loaded->textures[0]);
        CHECK(material.found == "second/rock.jpg.ktx2");
        CHECK(material.tried == TwoFolders("rock.jpg"));
        CHECK(material.hasAlpha);
        CHECK(material.hasHoles);
    }
    CHECK(setup->textures.SizeOf(loaded->textures[0]) == render::TextureSize{.width = 8, .height = 4});

    // The third material has the checkerboard, with the names that were tried.
    const asset_loading::MaterialTexture& gone = loaded->materials[2];
    REQUIRE(setup->loader->MissingTexture().has_value());
    CHECK(gone.texture == *setup->loader->MissingTexture());
    CHECK(gone.found.empty());
    CHECK(gone.tried == TwoFolders("gone.jpg"));
    CHECK_FALSE(gone.hasAlpha);
    CHECK_FALSE(gone.hasHoles);
    CHECK(setup->textures.SizeOf(gone.texture) ==
          render::TextureSize{.width = asset_loading::kMissingTextureSide,
                              .height = asset_loading::kMissingTextureSide});
    CHECK(setup->textures.Count() == 2);

    // Releasing the model leaves only the checkerboard, which goes with the loader.
    setup->loader->Release(*loaded);
    CHECK(loaded->meshes.empty());
    CHECK(loaded->textures.empty());
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    setup->loader.reset();
    CHECK(setup->textures.Count() == 0);
}

TEST_CASE("[0010-CA-09] a model and its texture go from a folder of the disk to the GPU") {
    const Model model = ModelWith({"rock.jpg"});
    const std::filesystem::path folder =
        nexum::test_support::FreshFolder("model_loader_test_output", "folder");
    WriteFile(folder / "models" / "rock.nxmodel", BytesOf(model));
    WriteFile(folder / "second" / "rock.jpg.ktx2", TextureBytes(8, 4, true));
    auto source = asset_loading::FolderSource::Open(folder);
    REQUIRE_MESSAGE(source.has_value(), (source ? "" : source.error().message));
    // The other mount of the setup has no file, so every byte comes from the disk.
    auto setup = MakeSetup({});
    REQUIRE(setup->vfs.Mount(std::move(*source), 1).has_value());

    auto loaded = Load(*setup, "models/rock.nxmodel");
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? "" : loaded.error().message));

    CHECK(loaded->model == model);
    REQUIRE(loaded->meshes.size() == 2);
    CHECK(setup->meshes.BoneCountOf(loaded->meshes[0]) == 1U);
    CHECK(loaded->meshes[1] == render::MeshHandle{});
    REQUIRE(loaded->materials.size() == 1);
    CHECK(loaded->materials[0].found == "second/rock.jpg.ktx2");
    CHECK(loaded->materials[0].hasAlpha);
    REQUIRE(loaded->textures.size() == 1);
    CHECK(loaded->materials[0].texture == loaded->textures[0]);
    CHECK(setup->textures.SizeOf(loaded->textures[0]) == render::TextureSize{.width = 8, .height = 4});
    CHECK_FALSE(setup->loader->MissingTexture().has_value());
    setup->loader->Release(*loaded);
}

TEST_CASE("[0004-CA-08] a reading delayed by 2 seconds stops no frame") {
    const Model model = ModelWith({"rock.jpg"});
    auto setup = MakeSetup({{.name = "models/rock.nxmodel", .bytes = BytesOf(model)},
                            {.name = "first/rock.jpg.ktx2", .bytes = TextureBytes(4, 4, false)}},
                           {"models/rock.nxmodel"});

    const auto started =
        setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = TwoFolders});
    REQUIRE(started.has_value());

    // Frames of about 10 ms, each one polling the workers and moving the loading on.
    const time::MonotonicClock clock;
    time::Seconds longestFrame{0.0};
    int framesWhileReading = 0;
    LoadState state = LoadState::Reading;
    while (state != LoadState::Done && clock.Elapsed() < kPatience) {
        // A frame that starts while the worker reads, even one that would wait until the reading ended.
        const bool reading = state == LoadState::Reading;
        const time::MonotonicClock frame;
        setup->workers->Poll();
        state = setup->loader->Step();
        if (reading) {
            ++framesWhileReading;
            longestFrame = std::max(longestFrame, frame.Elapsed());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    MESSAGE("frames while reading: ", framesWhileReading, ", the longest: ", longestFrame.count() * 1000.0,
            " ms");

    REQUIRE(state == LoadState::Done);
    CHECK(clock.Elapsed() >= time::Seconds{2.0});
    // About 200 frames of 10 ms passed during the 2 seconds; even a slow machine runs far more than 20.
    CHECK(framesWhileReading >= 20);
    CHECK(longestFrame < time::Seconds{0.1});
    const auto loaded = setup->loader->Take();
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? "" : loaded.error().message));
    CHECK(loaded->textures.size() == 1);
}

TEST_CASE("[0004-CA-08] the sending stops when the budget of the frame is spent, after one thing at least") {
    const Model model = ModelWith({"rock.jpg", "sand.jpg", "gone.jpg"});
    const std::vector<MemorySource::File> files = {
        {.name = "models/rock.nxmodel", .bytes = BytesOf(model)},
        {.name = "first/rock.jpg.ktx2", .bytes = TextureBytes(4, 4, false)},
        {.name = "first/sand.jpg.ktx2", .bytes = TextureBytes(2, 2, false)},
    };
    // The checkerboard, two textures and three triangles.
    constexpr int kThings = 6;

    SUBCASE("a budget of 0 sends one thing in each frame") {
        auto setup = MakeSetup(files);
        REQUIRE(
            setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = TwoFolders}));
        LoadState state = WaitForTheReading(*setup, time::Seconds{0.0});
        int frames = 1;
        CHECK(setup->textures.Count() == 1);
        while (state == LoadState::Sending) {
            state = setup->loader->Step(time::Seconds{0.0});
            ++frames;
        }
        CHECK(state == LoadState::Done);
        CHECK(frames == kThings);
        CHECK(setup->meshes.Count() == 3);
        CHECK(setup->textures.Count() == 3);
    }

    SUBCASE("a large budget sends everything in one frame") {
        auto setup = MakeSetup(files);
        REQUIRE(
            setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = TwoFolders}));
        CHECK(WaitForTheReading(*setup, kNoLimit) == LoadState::Done);
        CHECK(setup->meshes.Count() == 3);
        CHECK(setup->textures.Count() == 3);
    }
}

TEST_CASE(
    "[0004-CA-08] a cut or invalid file is refused with its name and the reason, and the loading goes on") {
    const Model model = ModelWith({"rock.jpg"});
    const Bytes cutModel = Cut(BytesOf(model));
    const Bytes cutTexture = Cut(TextureBytes(4, 4, false));
    const Bytes notAModel = {std::byte{'n'}, std::byte{'o'}};
    const auto modelReason = assets::ParseModel(cutModel);
    const auto textureReason = assets::ParseTexture(cutTexture);
    const auto notAModelReason = assets::ParseModel(notAModel);
    REQUIRE_FALSE(modelReason.has_value());
    REQUIRE_FALSE(textureReason.has_value());
    REQUIRE_FALSE(notAModelReason.has_value());

    auto setup = MakeSetup({{.name = "models/cut.nxmodel", .bytes = cutModel},
                            {.name = "models/no.nxmodel", .bytes = notAModel},
                            {.name = "models/rock.nxmodel", .bytes = BytesOf(model)},
                            {.name = "models/other.nxmodel", .bytes = BytesOf(ModelWith({"other.jpg"}))},
                            {.name = "first/rock.jpg.ktx2", .bytes = cutTexture},
                            {.name = "first/other.jpg.ktx2", .bytes = TextureBytes(4, 4, false)}});

    CHECK(ReasonOf(Load(*setup, "models/cut.nxmodel")) ==
          "the model models/cut.nxmodel is not valid: " + modelReason.error().message);
    CHECK(ReasonOf(Load(*setup, "models/no.nxmodel")) ==
          "the model models/no.nxmodel is not valid: " + notAModelReason.error().message);
    CHECK(ReasonOf(Load(*setup, "models/rock.nxmodel")) ==
          "the texture first/rock.jpg.ktx2 is not valid: " + textureReason.error().message);
    CHECK(ReasonOf(Load(*setup, "models/none.nxmodel")) ==
          "could not read the model models/none.nxmodel: the file models/none.nxmodel does not exist");
    // Nothing reached the GPU.
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);

    // The same loader loads a valid model afterwards.
    auto other = Load(*setup, "models/other.nxmodel");
    REQUIRE_MESSAGE(other.has_value(), (other ? "" : other.error().message));
    CHECK(other->materials.at(0).found == "first/other.jpg.ktx2");
    setup->loader->Release(*other);
}

TEST_CASE("[0004-CA-08] a mesh the GPU refuses fails the model, and what was sent of it is released") {
    // Room for one mesh, and the model has two.
    auto setup =
        MakeSetup({{.name = "models/two.nxmodel", .bytes = BytesOf(ModelWith({"rock.jpg", "gone.jpg"}))},
                   {.name = "first/rock.jpg.ktx2", .bytes = TextureBytes(4, 4, false)}},
                  {}, 1);

    CHECK(ReasonOf(Load(*setup, "models/two.nxmodel")) ==
          "could not send mesh 1 of the model models/two.nxmodel to the GPU: the mesh store is full (1 "
          "meshes)");
    CHECK(setup->meshes.Count() == 0);
    // Only the checkerboard of the loader stays.
    CHECK(setup->textures.Count() == 1);
}

TEST_CASE("the loader refuses a second model while one loads or waits, and gives nothing before it is done") {
    auto setup = MakeSetup({{.name = "models/rock.nxmodel", .bytes = BytesOf(ModelWith({"rock.jpg"}))}},
                           {"models/rock.nxmodel"});

    CHECK(setup->loader->State() == LoadState::Idle);
    const auto early = setup->loader->Take();
    REQUIRE_FALSE(early.has_value());
    CHECK(early.error().message == "the loader has no model to give: it is not done");

    REQUIRE(setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = TwoFolders}));
    CHECK(setup->loader->State() == LoadState::Reading);
    const auto second =
        setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = {}});
    REQUIRE_FALSE(second.has_value());
    CHECK(second.error().message == "the loader is already loading the model models/rock.nxmodel");
    const auto reading = setup->loader->Take();
    REQUIRE_FALSE(reading.has_value());
    CHECK(reading.error().message == "the loader has no model to give: it is not done");

    CHECK(WaitForTheReading(*setup, kNoLimit) == LoadState::Done);
    const auto waiting =
        setup->loader->Start(ModelRequest{.model = "models/rock.nxmodel", .textureNames = {}});
    REQUIRE_FALSE(waiting.has_value());
    CHECK(waiting.error().message == "the loader has a model that was not taken yet");

    auto loaded = setup->loader->Take();
    REQUIRE(loaded.has_value());
    CHECK(setup->loader->State() == LoadState::Idle);
    setup->loader->Release(*loaded);
}

TEST_CASE("the checkerboard of a missing texture has magenta and black squares") {
    const core::Image image = asset_loading::MissingTextureImage();
    REQUIRE(image.Width() == asset_loading::kMissingTextureSide);
    REQUIRE(image.Height() == asset_loading::kMissingTextureSide);
    const core::Rgba8 magenta{.r = 255, .g = 0, .b = 255, .a = 255};
    const core::Rgba8 black{.r = 0, .g = 0, .b = 0, .a = 255};
    CHECK(image.At(0, 0) == magenta);
    CHECK(image.At(7, 7) == magenta);
    CHECK(image.At(8, 0) == black);
    CHECK(image.At(0, 8) == black);
    CHECK(image.At(8, 8) == magenta);
    CHECK(image.At(63, 63) == magenta);
    CHECK(image.At(63, 0) == black);
}
