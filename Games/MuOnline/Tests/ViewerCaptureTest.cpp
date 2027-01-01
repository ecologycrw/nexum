// The capture of the model viewer (CA-18 of slice 4): the puppet of the proof scene, with a mesh in each
// state and a clip of 4 keys, loaded through the VFS as a model of the cache; the frame it is drawn at, tick
// 10 with α 0.5, between key 1 and key 2; and the image, 640 × 480 with the background around the puppet. The
// comparison with the approved image is the visual proof, in tests/visual. A model that cannot be opened
// ends the capture with the reason (CA-11 of slice 5, the decision of the owner in T19). The capture with the
// tools of the viewer over the proof scene is 1024 x 768, with the puppet in the center that the panels leave
// free (CA-15 of slice 5), and, since slice 6, 1280 x 768, with the three tabs of the left side (CA-13). The
// log of each capture counts the model from the scene alone, and the tools from the overlay alone (CA-11 of
// slice 6). The puppet in parts, a skeleton without meshes and one part for each mesh of the puppet, draws
// the pixels of the whole puppet (CA-07 of slice 6); its comparison with the approved image of slice 4 is the
// visual proof visual_proof_0006_puppet_parts.
#include <doctest/doctest.h>

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/MonsterFigure.hpp"
#include "Mu/Viewer/ViewerCapture.hpp"
#include "Nexum/Animation/PartFit.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "RepositoryCharacters.hpp"
#include "ViewerSetup.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace core = nexum::core;
using mu::viewer::CaptureSource;
using nexum::time::Seconds;

constexpr std::size_t kLimit = std::size_t{1} << 20U;

[[nodiscard]] CaptureSource ProofSource() {
    auto source = mu::viewer::ProofSceneSource();
    REQUIRE_MESSAGE(source.has_value(), (source ? "" : source.error().message));
    return std::move(*source);
}

[[nodiscard]] nexum::assets::Model ReadModel(const nexum::assets::Vfs& vfs, std::string_view name) {
    auto bytes = vfs.Read(mu::assets::ModelCacheName(name), kLimit);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    auto model = nexum::assets::ParseModel(*bytes);
    REQUIRE_MESSAGE(model.has_value(), (model ? "" : model.error().message));
    return std::move(*model);
}

[[nodiscard]] nexum::assets::Model ReadPuppet(const CaptureSource& source) {
    return ReadModel(*source.vfs, source.name);
}

[[nodiscard]] mu::viewer::PartsSource ProofParts() {
    auto source = mu::viewer::ProofScenePartsSource();
    REQUIRE_MESSAGE(source.has_value(), (source ? "" : source.error().message));
    return std::move(*source);
}

[[nodiscard]] nexum::assets::Texture ReadTexture(const CaptureSource& source, const std::string& name) {
    const auto paths = mu::assets::TexturePathsIn(source.textureFolders, name);
    REQUIRE(paths.size() == 1);
    auto bytes = source.vfs->Read(paths.front(), kLimit);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    auto texture = nexum::assets::ParseTexture(*bytes);
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    return std::move(*texture);
}

// The log, the video and the GPU of the tests that draw, destroyed in the reverse order.
struct Gpu {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;

    Gpu(nexum::platform::VideoSystem startedVideo, nexum::render::GpuDevice createdDevice)
        : video(std::move(startedVideo)), device(std::move(createdDevice)) {}
};

// The number at the start of `text`, and the text after it; nothing when `text` does not start with a digit.
[[nodiscard]] std::optional<std::pair<std::uint64_t, std::string_view>> LeadingNumber(std::string_view text) {
    std::uint64_t number = 0;
    const auto read = std::from_chars(text.data(), text.data() + text.size(), number);
    if (read.ec != std::errc{} || read.ptr == text.data()) {
        return std::nullopt;
    }
    return std::pair{number, text.substr(static_cast<std::size_t>(read.ptr - text.data()))};
}

[[nodiscard]] std::unique_ptr<Gpu> StartGpu() {
    auto video = nexum::platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = nexum::render::GpuDevice::Create(*video, nexum::render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    return std::make_unique<Gpu>(std::move(*video), std::move(*device));
}

} // namespace

TEST_CASE(
    "[0004-CA-18] the puppet of the proof scene has 3 bones, a clip of 4 keys and a mesh in each state") {
    const CaptureSource source = ProofSource();
    CHECK(source.name == "proof/puppet");
    const nexum::assets::Model puppet = ReadPuppet(source);
    REQUIRE(puppet.bones.size() == 3);
    CHECK(puppet.bones[0].parent == -1);
    CHECK(puppet.bones[1].parent == 0);
    CHECK(puppet.bones[2].parent == 1);
    REQUIRE(puppet.clips.size() == 1);
    CHECK(puppet.clips[0].keyCount == 4);
    CHECK_FALSE(puppet.clips[0].lockRootXY);

    // The body, the arm and the glow, in this order: the meshes that blend are drawn in the order they come.
    REQUIRE(puppet.meshes.size() == 3);
    const std::vector<mu::assets::MeshState> expected{
        mu::assets::MeshState::Opaque, mu::assets::MeshState::CutAndBlend, mu::assets::MeshState::Glow};
    const std::vector<std::size_t> triangles{12, 12, 2};
    // The arm has a second square of texels, for its back face.
    const std::vector<std::uint32_t> widths{16, 32, 16};
    for (std::size_t index = 0; index < puppet.meshes.size(); ++index) {
        CAPTURE(index);
        const nexum::assets::ModelMesh& mesh = puppet.meshes[index];
        const nexum::assets::ModelMaterial& material = puppet.materials.at(mesh.material);
        const nexum::assets::Texture texture = ReadTexture(source, material.texture);
        const mu::assets::MeshState state = mu::assets::StateOfMesh(
            mu::assets::MeshOfModel{
                .index = index,
                .texture = mesh.material,
                .tags = material.tags,
                .file = mu::assets::MeshTexture{.hasAlpha = texture.hasAlpha, .hasHoles = texture.hasHoles}},
            1.0F, mu::assets::MeshesOfData{});
        CHECK(state == expected[index]);
        CHECK(mesh.indices.size() == triangles[index] * 3);
        CHECK(texture.image.Width() == widths[index]);
        CHECK(texture.image.Height() == 16);
    }

    // The arm has holes, which the cut leaves out, and a border half transparent, which is blended.
    const nexum::assets::Texture arm = ReadTexture(source, puppet.materials[1].texture);
    std::set<std::uint8_t> alphas;
    for (const core::Rgba8 pixel : arm.image.Pixels()) {
        alphas.insert(pixel.a);
    }
    CHECK(alphas == std::set<std::uint8_t>{0, 128, 255});
}

TEST_CASE("[0004-CA-18] the capture draws tick 10 with alpha 0.5, where the arm is between key 1 and key 2") {
    const auto gpu = StartGpu();
    const CaptureSource source = ProofSource();
    auto meshes = nexum::render::MeshStore::Create(gpu->device, 8);
    REQUIRE(meshes.has_value());
    auto textures = nexum::render::TextureStore::Create(gpu->device, 8);
    REQUIRE(textures.has_value());
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));
    nexum::asset_loading::ModelLoader loader(**workers, *source.vfs, *meshes, *textures);
    const auto viewer =
        mu::viewer::ModelViewer::Start(**workers, loader, source.textureFolders, gpu->log, Seconds{0.0});
    const auto opened = viewer->Open(source.name);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
    const nexum::time::MonotonicClock clock;
    while (viewer->Loading() && clock.Elapsed() < mu::viewer::kCaptureLoadingPatience) {
        const auto framed = viewer->Frame(Seconds{0.0}, Seconds{0.0}, mu::viewer::kCaptureSize);
        REQUIRE_MESSAGE(framed.has_value(), (framed ? "" : framed.error().message));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(viewer->ModelShown());
    CHECK(viewer->Ticks().ElapsedTicks() == 0);

    const auto ran = mu::viewer::RunToTheCapture(*viewer);
    REQUIRE_MESSAGE(ran.has_value(), (ran ? "" : ran.error().message));
    CHECK(viewer->Ticks().ElapsedTicks() == mu::viewer::kCaptureTick);
    CHECK(viewer->Ticks().Alpha() == mu::viewer::kCaptureAlpha);
    // 10 ticks of 0.25 key from key 0, which left key 1 at tick 8. The drawing moves it on by α, to 2.625:
    // the displayed pose blends key 1 and key 2 (Nexum/Animation/DisplayedPose.hpp).
    CHECK(viewer->Speed() == doctest::Approx(0.25F));
    CHECK(viewer->Cursor() == nexum::animation::ClipCursor{.frame = 2.5F, .previousKey = 1});
    CHECK(viewer->Scene().Draws().size() == 3);
}

TEST_CASE("[0004-CA-18] the capture of the proof scene is 640 x 480, with the background around the puppet") {
    const auto gpu = StartGpu();
    const CaptureSource source = ProofSource();
    auto image = mu::viewer::CaptureModel(gpu->device, source, gpu->log);
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    CHECK(image->Width() == 640);
    CHECK(image->Height() == 480);
    for (const auto& [x, y] :
         {std::pair<std::uint32_t, std::uint32_t>{0, 0}, {639, 0}, {0, 479}, {639, 479}}) {
        CAPTURE(x);
        CAPTURE(y);
        CHECK(image->At(x, y) == mu::viewer::kBackground);
    }
    // Far from a single color: the checkerboard, the letter, the faces in the light and in the shade, the arm
    // and the glow.
    std::set<std::tuple<std::uint8_t, std::uint8_t, std::uint8_t>> colors;
    for (const core::Rgba8 pixel : image->Pixels()) {
        colors.insert({pixel.r, pixel.g, pixel.b});
    }
    CHECK(colors.size() >= 12);
    bool found = false;
    for (const auto& entry : gpu->sink.Entries()) {
        found = found || entry.message ==
                             "the capture of the model proof/puppet drew 3 meshes with 26 triangles, "
                             "at tick 10 with alpha 0.5";
    }
    CHECK(found);
}

TEST_CASE("[0005-CA-11] the capture of a model that cannot be opened ends with the reason") {
    // The window goes on without a model that cannot be opened, but a capture fails, so its proof fails too
    // (the decision of the owner in slice 5, T19).
    const auto gpu = StartGpu();
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    std::vector<std::byte> broken;
    for (const viewer_test_cache::CacheFile& file : *files) {
        if (file.name == viewer_test_cache::kBrokenPath) {
            broken = file.bytes;
        }
    }
    const auto parsed = nexum::assets::ParseModel(broken);
    REQUIRE_FALSE(parsed.has_value());
    auto vfs = std::make_unique<nexum::assets::Vfs>();
    REQUIRE(vfs->Mount(std::make_unique<viewer_setup::MemorySource>(std::move(*files),
                                                                    std::chrono::milliseconds{0}),
                       0)
                .has_value());
    const CaptureSource source{
        .vfs = std::move(vfs), .name = std::string(viewer_test_cache::kBrokenName), .textureFolders = {}};

    const auto image = mu::viewer::CaptureModel(gpu->device, source, gpu->log);
    REQUIRE_FALSE(image.has_value());
    CHECK(image.error().message ==
          "the model models/test/broken.nxmodel is not valid: " + parsed.error().message);
}

TEST_CASE("[0005-CA-15] [0006-CA-13] the capture with the tools is 1280 x 768, with the panels around the "
          "puppet") {
    const auto gpu = StartGpu();
    const core::Result<mu::characters::CharactersData> data = repository_characters::RepositoryData();
    auto image = mu::viewer::CaptureProofSceneWithTools(gpu->device, data, gpu->log);
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    CHECK(image->Width() == mu::viewer::kToolsCaptureSize.width);
    CHECK(image->Height() == mu::viewer::kToolsCaptureSize.height);
    CHECK(image->Width() == 1280);
    CHECK(image->Height() == 768);

    // The menu and the panels cover the corners, and the scene shows only in the free center, as wide as in
    // slice 5 and 204 pixels further right: near its top left corner, the background, and in its middle, the
    // body of the puppet.
    for (const auto& [x, y] :
         {std::pair<std::uint32_t, std::uint32_t>{0, 0}, {1279, 0}, {0, 767}, {1279, 767}, {716, 700}}) {
        CAPTURE(x);
        CAPTURE(y);
        CHECK(image->At(x, y) != mu::viewer::kBackground);
    }
    CHECK(image->At(434, 60) == mu::viewer::kBackground);
    CHECK(image->At(1004, 490) == mu::viewer::kBackground);
    CHECK(image->At(716, 265) != mu::viewer::kBackground);

    // The puppet drawn as in slice 4, and the tools over it.
    const std::string drawn =
        "the capture of the model proof/puppet drew 3 meshes with 26 triangles, at tick 10 "
        "with alpha 0.5, and the tools over it drew ";
    bool found = false;
    bool noCache = false;
    for (const auto& entry : gpu->sink.Entries()) {
        found = found || entry.message.starts_with(drawn);
        noCache = noCache || entry.message == "the list of models is empty: no cache is open";
    }
    CHECK(found);
    CHECK(noCache);
}

TEST_CASE("[0006-CA-11] the log of a capture counts the model apart from the commands of the tools over it") {
    // The same puppet, without the tools and with them: the meshes and the triangles of the model come from
    // the scene alone, and those of the tools from the overlay alone (P-0047).
    const auto gpu = StartGpu();
    const CaptureSource source = ProofSource();
    const auto alone = mu::viewer::CaptureModel(gpu->device, source, gpu->log);
    REQUIRE_MESSAGE(alone.has_value(), (alone ? "" : alone.error().message));
    const core::Result<mu::characters::CharactersData> data = repository_characters::RepositoryData();
    const auto withTools = mu::viewer::CaptureProofSceneWithTools(gpu->device, data, gpu->log);
    REQUIRE_MESSAGE(withTools.has_value(), (withTools ? "" : withTools.error().message));

    const std::string model =
        "the capture of the model proof/puppet drew 3 meshes with 26 triangles, at tick 10 with alpha 0.5";
    const std::string tools = model + ", and the tools over it drew ";
    std::vector<std::string> lines;
    for (const auto& entry : gpu->sink.Entries()) {
        if (entry.message.starts_with("the capture of the model ")) {
            lines.push_back(entry.message);
        }
    }
    REQUIRE(lines.size() == 2);
    CHECK(lines[0] == model);
    CAPTURE(lines[1]);
    REQUIRE(lines[1].starts_with(tools));

    // "<commands> commands with <triangles> triangles": the tools draw at least one command, of at least one
    // triangle each.
    const auto commands = LeadingNumber(std::string_view(lines[1]).substr(tools.size()));
    REQUIRE(commands.has_value());
    REQUIRE(commands->second.starts_with(" commands with "));
    const auto triangles = LeadingNumber(commands->second.substr(std::string_view(" commands with ").size()));
    REQUIRE(triangles.has_value());
    CHECK(triangles->second == " triangles");
    CHECK(commands->first >= 1);
    CHECK(triangles->first >= commands->first);
}

TEST_CASE("[0006-CA-07] the puppet in parts is a skeleton without meshes and one part for each mesh of the "
          "puppet, opened as a body of the light of a loose model") {
    const CaptureSource whole = ProofSource();
    const nexum::assets::Model puppet = ReadPuppet(whole);
    const mu::viewer::PartsSource source = ProofParts();

    // The skeleton: the bones and the clip of the puppet, and nothing to draw.
    const nexum::assets::Model bones = ReadModel(*source.vfs, mu::viewer::kProofBonesName);
    CHECK(bones.bones == puppet.bones);
    CHECK(bones.clips == puppet.clips);
    CHECK(bones.materials.empty());
    CHECK(bones.meshes.empty());

    // Each part: one mesh of the puppet, in its order, with the material it uses, over the same bones, and a
    // clip of 1 key with the arm hanging down, which no frame of the capture shows.
    REQUIRE(puppet.meshes.size() == mu::viewer::kProofPartNames.size());
    for (std::size_t index = 0; index < puppet.meshes.size(); ++index) {
        CAPTURE(index);
        const nexum::assets::Model part = ReadModel(*source.vfs, mu::viewer::kProofPartNames[index]);
        CHECK(part.bones == puppet.bones);
        REQUIRE(part.clips.size() == 1);
        CHECK(part.clips[0].keyCount == 1);
        // The arm, the second bone, turns 0 in the key of the part, and 30° and 60° in keys 1 and 2 of the
        // puppet, which the capture blends.
        REQUIRE(part.clips[0].eulerAngles.size() == 3);
        CHECK(part.clips[0].eulerAngles[1] == core::Vec3{0.0F, 0.0F, 0.0F});
        CHECK(puppet.clips[0].eulerAngles[(1 * 4) + 1] != core::Vec3{0.0F, 0.0F, 0.0F});
        CHECK(puppet.clips[0].eulerAngles[(1 * 4) + 2] != core::Vec3{0.0F, 0.0F, 0.0F});
        nexum::assets::ModelMesh expected = puppet.meshes[index];
        REQUIRE(part.materials.size() == 1);
        CHECK(part.materials[0] == puppet.materials.at(expected.material));
        expected.material = 0;
        REQUIRE(part.meshes.size() == 1);
        CHECK(part.meshes[0] == expected);
        const auto fits =
            nexum::animation::CheckPartFits(mu::viewer::kProofPartNames[index], part, bones.bones);
        CHECK_MESSAGE(fits.has_value(), (fits ? "" : fits.error().message));
    }

    // The data: the skeleton is the model of the player, and the monster is the body of the three parts, in
    // the order of the meshes of the puppet, with their textures in the folder of the puppet, lit as a loose
    // model is: the floor of the viewer plus the light of the look level 0, and the glow at the strength 1.
    CHECK(source.data.player.model == mu::viewer::kProofBonesName);
    REQUIRE(source.monster < source.data.monsters.size());
    CHECK(source.data.monsters[source.monster].name == mu::viewer::kProofPartsName);
    const auto figure = mu::viewer::MonsterFigure(source.data, source.monster);
    REQUIRE_MESSAGE(figure.has_value(), (figure ? "" : figure.error().message));
    CHECK(figure->body);
    const std::vector<std::string_view> names{mu::viewer::kProofBonesName, mu::viewer::kProofPartNames[0],
                                              mu::viewer::kProofPartNames[1], mu::viewer::kProofPartNames[2]};
    REQUIRE(figure->figure.models.size() == names.size());
    for (std::size_t model = 0; model < names.size(); ++model) {
        CAPTURE(model);
        CHECK(figure->figure.models[model].name == names[model]);
        CHECK(figure->figure.models[model].textureFolders == whole.textureFolders);
    }
    const mu::assets::ModelLighting loose;
    CHECK(figure->lighting.body == loose.body);
    CHECK(figure->lighting.body == core::Vec3{mu::assets::kViewerBodyLight, mu::assets::kViewerBodyLight,
                                              mu::assets::kViewerBodyLight});
    CHECK(figure->lighting.glowStrength == loose.glowStrength);
    CHECK(figure->lighting.alpha == loose.alpha);
    CHECK(figure->lighting.lightOn == loose.lightOn);
    CHECK_FALSE(figure->meshes.hidden.has_value());
    CHECK_FALSE(figure->meshes.glow.has_value());
}

TEST_CASE("[0006-CA-07] the capture of the puppet in parts draws the pixels of the capture of the whole "
          "puppet") {
    const auto gpu = StartGpu();
    const auto whole = mu::viewer::CaptureModel(gpu->device, ProofSource(), gpu->log);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    const auto parts = mu::viewer::CaptureProofSceneInParts(gpu->device, gpu->log);
    REQUIRE_MESSAGE(parts.has_value(), (parts ? "" : parts.error().message));
    REQUIRE(parts->Width() == whole->Width());
    REQUIRE(parts->Height() == whole->Height());
    CHECK(parts->Width() == mu::viewer::kCaptureSize.width);
    CHECK(parts->Height() == mu::viewer::kCaptureSize.height);

    // The same GPU draws the same pixels: no pixel differs, in any channel.
    std::size_t different = 0;
    std::string firstDifferent = "none";
    for (std::uint32_t y = 0; y < whole->Height(); ++y) {
        for (std::uint32_t x = 0; x < whole->Width(); ++x) {
            if (parts->At(x, y) != whole->At(x, y)) {
                if (different == 0) {
                    firstDifferent = std::to_string(x) + ", " + std::to_string(y);
                }
                ++different;
            }
        }
    }
    CAPTURE(firstDifferent);
    CHECK(different == 0);

    // The figure is a monster of three parts, and its capture draws the meshes and the triangles of the
    // puppet.
    const std::string loaded = "loaded the monster Proof Puppet in Parts in ";
    const std::string counts = " ms: 3 of 3 meshes of its 3 parts drawn, 3 textures, 1 clips of the model "
                               "proof/puppet_bones";
    bool foundLoaded = false;
    bool foundDrawn = false;
    for (const auto& entry : gpu->sink.Entries()) {
        foundLoaded = foundLoaded || (entry.message.starts_with(loaded) && entry.message.ends_with(counts));
        foundDrawn = foundDrawn || entry.message ==
                                       "the capture of the monster Proof Puppet in Parts drew 3 meshes with "
                                       "26 triangles, at tick 10 with alpha 0.5";
    }
    CHECK(foundLoaded);
    CHECK(foundDrawn);
}
