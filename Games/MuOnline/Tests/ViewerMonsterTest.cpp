// The monsters of the model viewer (CA-07, CA-08 and CA-10 of slice 6). A monster with a monster model opens
// the model alone, with its textures in the folder that its data give, and is drawn with what its data decide
// of its meshes: the hidden mesh is left out, and the glow mesh is added to the image, with the strength of
// the data. A monster with the body of a character, as the Skeleton, opens the model of the player and the
// parts of its body, with their textures in the folder of the body, and is drawn over the pose of the model
// of the player, as a character is. Either way, the light of the body is the floor of the viewer, 0.5, plus
// the light of its look level (the spec of the light and materials of the knowledge center, sections 3, 5, 6
// and 6.1, and its spec of the animations, sections 8.2, 8.4 and 8.5). A monster model that the cache does
// not have and a part of a body that does not fit the skeleton leave the viewer without a figure, with the
// reason, and the loose models still open. The effect is seen where the criteria say: the scene of a frame,
// with the meshes drawn and the light of each, the stores of the GPU, the failure that the panels read and
// the log. The monsters of the tests are the Nexum's own, in the cache of the tests of the viewer
// (ViewerTestCache.hpp); the figure of each monster of the data file of the repository is checked without the
// GPU.
#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/MonsterDrawing.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/MonsterFigure.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "RepositoryCharacters.hpp"
#include "ViewerSetup.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace asset_loading = nexum::asset_loading;
namespace assets = nexum::assets;
namespace core = nexum::core;
namespace render = nexum::render;
using mu::assets::MeshState;
using mu::characters::CharactersData;
using mu::viewer::FigureKind;
using mu::viewer::FigureModel;
using mu::viewer::FigureRequest;
using mu::viewer::MonsterFigureRequest;
using nexum::debug::LogLevel;
using viewer_setup::kNoTime;
using viewer_setup::RunFrame;
using viewer_setup::WaitForTheLoading;
using viewer_setup::WaitForTheModel;
using viewer_test_cache::kBeast;
using viewer_test_cache::kBones;
using viewer_test_cache::kEliteBeast;
using viewer_test_cache::kLostBeast;
using viewer_test_cache::kQueenBeast;
using viewer_test_cache::kStrayBones;

using Sink = nexum::test_support::MemoryLogSink;
using Setup = viewer_setup::Setup<Sink>;

// The folder of textures that the viewer was given (--textures), which a monster does not use.
constexpr std::string_view kViewerTextures = "textures/other";

// The light of the body of a monster on the floor of the viewer, 0.5, at the look levels 0, 1 and 3, whose
// lights are 0.2, −0.4 and 1.5 (the spec of the light, section 3).
constexpr float kLevel0Light = 0.7F;
constexpr float kLevel1Light = 0.1F;
constexpr float kLevel3Light = 2.0F;

// A viewer without a figure, over the cache of the tests of the viewer, given the folder of textures
// kViewerTextures.
[[nodiscard]] std::unique_ptr<Setup> MakeSetup() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return viewer_setup::MakeSetupOf<Sink>(std::move(*files), std::chrono::milliseconds{0},
                                           {std::string(kViewerTextures)});
}

void OpenMonster(Setup& setup, const CharactersData& data, std::size_t monster) {
    const auto opened = setup.viewer->OpenMonster(data, monster);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
}

// The scene of a frame without ticks of the monster `monster` of the data of the tests, once it is shown.
[[nodiscard]] std::span<const render::MeshDraw> DrawsOf(Setup& setup, const CharactersData& data,
                                                        std::size_t monster) {
    OpenMonster(setup, data, monster);
    WaitForTheModel(setup);
    RunFrame(setup, kNoTime);
    return setup.viewer->Scene().Draws();
}

[[nodiscard]] std::string ErrorOf(const core::Result<void>& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

// Where the line is in the log, counted from 0; the number of lines when it is not there.
[[nodiscard]] std::size_t PlaceOf(const Setup& setup, LogLevel level, std::string_view text) {
    const auto entries = setup.sink.Entries();
    for (std::size_t place = 0; place < entries.size(); ++place) {
        if (entries[place].level == level && entries[place].message == text) {
            return place;
        }
    }
    return entries.size();
}

[[nodiscard]] bool HasLine(const Setup& setup, LogLevel level, std::string_view text) {
    return PlaceOf(setup, level, text) < setup.sink.Entries().size();
}

[[nodiscard]] bool Mentions(const Setup& setup, std::string_view text) {
    for (const auto& entry : setup.sink.Entries()) {
        if (entry.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// Whether the log has an Info line that starts with `start` and ends with `end`, for the lines with a time.
[[nodiscard]] bool HasLineAround(const Setup& setup, std::string_view start, std::string_view end) {
    for (const auto& entry : setup.sink.Entries()) {
        if (entry.level == LogLevel::Info && entry.message.starts_with(start) &&
            entry.message.ends_with(end)) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] std::vector<std::string> NamesOf(std::span<const asset_loading::LoadedModel> models) {
    std::vector<std::string> names;
    for (const asset_loading::LoadedModel& model : models) {
        names.push_back(model.name);
    }
    return names;
}

[[nodiscard]] std::vector<std::string> NamesOf(const FigureRequest& figure) {
    std::vector<std::string> names;
    for (const FigureModel& model : figure.models) {
        names.push_back(model.name);
    }
    return names;
}

[[nodiscard]] std::vector<std::vector<std::string>> FoldersOf(const FigureRequest& figure) {
    std::vector<std::vector<std::string>> folders;
    for (const FigureModel& model : figure.models) {
        folders.push_back(model.textureFolders);
    }
    return folders;
}

// The place of the bone of the palette, from the rows of its matrix.
[[nodiscard]] core::Vec3 PlaceOf(const render::PaletteBone& bone) {
    return core::Vec3{bone.rows[3], bone.rows[7], bone.rows[11]};
}

void CheckGray(const core::Vec3& color, float expected) {
    CHECK(color.x == doctest::Approx(expected));
    CHECK(color.y == doctest::Approx(expected));
    CHECK(color.z == doctest::Approx(expected));
}

// A mesh drawn as the knowledge center says of a mesh that does not glow, without an alpha channel, with the
// light of the body `light` and the light of the object on (the spec of the light, sections 4 and 5).
void CheckOpaque(const render::MeshDraw& draw, float light) {
    CHECK(draw.material.blending == render::Blending::None);
    CHECK(draw.material.writesDepth);
    CheckGray(draw.light.color, light);
    CHECK(draw.light.usesDirection);
    CHECK(draw.light.alpha == 1.0F);
}

// A glowing mesh: added to the image, without writing the depth and without the factor of the direction, with
// the light of the body times the strength of the glow (the spec of the light, sections 5 and 6).
void CheckGlow(const render::MeshDraw& draw, float light) {
    CHECK(draw.material.blending == render::Blending::Add);
    CHECK_FALSE(draw.material.writesDepth);
    CheckGray(draw.light.color, light);
    CHECK_FALSE(draw.light.usesDirection);
    CHECK(draw.light.alpha == 1.0F);
}

// The figure of the monster numbered `number` of the data of the repository.
[[nodiscard]] MonsterFigureRequest RepositoryFigure(const CharactersData& data, std::uint16_t number) {
    auto figure = mu::viewer::MonsterFigure(data, repository_characters::MonsterIndex(data, number));
    REQUIRE_MESSAGE(figure.has_value(), (figure ? "" : figure.error().message));
    return std::move(*figure);
}

} // namespace

TEST_CASE("[0006-CA-08] the figure of a monster is its monster model with the textures of the folder of its "
          "data, or the model of the player and the parts of its body, with what its data decide of its "
          "drawing") {
    const CharactersData data = repository_characters::RepositoryData();
    // The examples of the knowledge center (the spec of the animations, sections 8.2 and 8.4; the spec of the
    // light, sections 3 and 6.1). The Bull Fighter: the model monster/monster01, its textures in the folder
    // of the monsters, its helmet (mesh 0) hidden, at the look level 0.
    const MonsterFigureRequest bull = RepositoryFigure(data, 0);
    CHECK(bull.figure.name == "Bull Fighter");
    CHECK(bull.figure.kind == FigureKind::Monster);
    CHECK(NamesOf(bull.figure) == std::vector<std::string>{"monster/monster01"});
    CHECK(FoldersOf(bull.figure) == std::vector<std::vector<std::string>>{{"textures/monster"}});
    CHECK_FALSE(bull.body);
    CHECK(bull.meshes.hidden == std::optional<std::uint16_t>{0});
    CHECK_FALSE(bull.meshes.glow.has_value());
    CheckGray(bull.lighting.body, kLevel0Light);
    CHECK(bull.lighting.glowStrength == 1.0F);
    // The Elite Bull Fighter: the same model, with the helmet, at the look level 1.
    const MonsterFigureRequest elite = RepositoryFigure(data, 4);
    CHECK(NamesOf(elite.figure) == std::vector<std::string>{"monster/monster01"});
    CHECK_FALSE(elite.meshes.hidden.has_value());
    CheckGray(elite.lighting.body, kLevel1Light);
    // The Ice Queen: its mesh 2 glows with the strength 1, at the look level 3.
    const MonsterFigureRequest queen = RepositoryFigure(data, 25);
    CHECK(queen.meshes.glow == std::optional<std::uint16_t>{2});
    CHECK_FALSE(queen.meshes.hidden.has_value());
    CHECK(queen.lighting.glowStrength == 1.0F);
    CheckGray(queen.lighting.body, kLevel3Light);
    // The Skeleton (section 8.5): the model of the player, with its textures in the folder of the player, and
    // its body, skill/skeleton01, with the textures of the folder of the skills, drawn over the pose of the
    // player, without a hidden or a glowing mesh, at the look level 0.
    const MonsterFigureRequest skeleton = RepositoryFigure(data, 14);
    CHECK(skeleton.figure.name == "Skeleton");
    CHECK(skeleton.figure.kind == FigureKind::Monster);
    CHECK(skeleton.body);
    CHECK(NamesOf(skeleton.figure) == std::vector<std::string>{"player/player", "skill/skeleton01"});
    CHECK(FoldersOf(skeleton.figure) ==
          std::vector<std::vector<std::string>>{{"textures/player"}, {"textures/skill"}});
    CHECK_FALSE(skeleton.meshes.hidden.has_value());
    CHECK_FALSE(skeleton.meshes.glow.has_value());
    CheckGray(skeleton.lighting.body, kLevel0Light);
    CHECK(skeleton.lighting.glowStrength == 1.0F);

    // Every monster of the data: its name, its models and folders from its data, the meshes that its data
    // decide, and the light of its look level with the strength of its glow.
    for (std::size_t monster = 0; monster < data.monsters.size(); ++monster) {
        const mu::characters::Monster& chosen = data.monsters[monster];
        CAPTURE(chosen.name);
        auto figure = mu::viewer::MonsterFigure(data, monster);
        REQUIRE(figure.has_value());
        CHECK(figure->figure.name == chosen.name);
        CHECK(figure->figure.kind == FigureKind::Monster);
        if (const auto* model = std::get_if<mu::characters::MonsterModelIndex>(&chosen.figure)) {
            const mu::characters::ModelInFolder& look = data.monsterModels[model->index].look;
            CHECK_FALSE(figure->body);
            CHECK(NamesOf(figure->figure) == std::vector<std::string>{look.model});
            CHECK(FoldersOf(figure->figure) ==
                  std::vector<std::vector<std::string>>{{"textures/" + look.textures}});
        } else {
            CHECK(figure->body);
        }
        const mu::assets::MeshesOfData meshes = mu::characters::MeshesOfMonster(chosen);
        CHECK(figure->meshes.hidden == meshes.hidden);
        CHECK(figure->meshes.glow == meshes.glow);
        const std::optional<mu::assets::ModelLighting> lighting = mu::assets::ViewerMonsterLighting(
            chosen.lookLevel, mu::characters::GlowStrengthOfMonster(chosen));
        REQUIRE(lighting.has_value());
        CHECK(figure->lighting.body == lighting->body);
        CHECK(figure->lighting.glowStrength == lighting->glowStrength);
        CHECK(figure->lighting.alpha == 1.0F);
        CHECK(figure->lighting.lightOn);
    }

    // A monster that the data do not have.
    const std::size_t monsters = data.monsters.size();
    auto noMonster = mu::viewer::MonsterFigure(data, monsters);
    REQUIRE_FALSE(noMonster.has_value());
    CHECK(noMonster.error().message == "the data of the characters have " + std::to_string(monsters) +
                                           " monsters, so there is no monster " + std::to_string(monsters));
}

TEST_CASE("[0006-CA-08] a monster whose data do not make a figure is refused, with the reason") {
    // The reader of the data refuses these (Mu/Characters/CharactersData.hpp); the figure refuses them too,
    // rather than reading outside the data.
    CharactersData data = viewer_test_cache::TestCharactersData();
    data.monsters[kLostBeast].figure = mu::characters::MonsterModelIndex{.index = 2};
    auto noModel = mu::viewer::MonsterFigure(data, kLostBeast);
    REQUIRE_FALSE(noModel.has_value());
    CHECK(noModel.error().message ==
          "the monster Test Lost Beast takes the monster model 2, but the data of the characters have 2 "
          "monster models");

    data.monsters[kEliteBeast].lookLevel = 2;
    auto noLight = mu::viewer::MonsterFigure(data, kEliteBeast);
    REQUIRE_FALSE(noLight.has_value());
    CHECK(noLight.error().message ==
          "the monster Test Elite Beast has the look level 2, which has no known light");
}

TEST_CASE("[0006-CA-08] a monster loads its monster model with the textures of the folder of its data, and "
          "opens in place of the figure before") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenMonster(*setup, data, kBeast);
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == "Test Beast");
    WaitForTheModel(*setup);

    // Its textures in the folder of the monsters that the data give, and not in the folder that the viewer
    // was given, which only the loose models use, nor in the folder of the model, test.
    CHECK(HasLine(*setup, LogLevel::Info,
                  "loading the model test/beast, with its textures looked for in textures/monster"));
    CHECK_FALSE(Mentions(*setup, "textures/other"));
    CHECK_FALSE(Mentions(*setup, "is not in the cache"));
    CHECK(HasLineAround(*setup, "loaded the monster Test Beast in ",
                        " ms: 2 of 3 meshes drawn, 3 textures, 7 clips of the model test/beast"));
    CHECK_FALSE(setup->viewer->Failure().has_value());

    const std::span<const asset_loading::LoadedModel> models = setup->viewer->FigureModels();
    CHECK(NamesOf(models) == std::vector<std::string>{"models/test/beast.nxmodel"});
    REQUIRE(models.size() == 1);
    REQUIRE(models.front().materials.size() == viewer_test_cache::kBeastPaths.size());
    for (std::size_t material = 0; material < viewer_test_cache::kBeastPaths.size(); ++material) {
        CAPTURE(material);
        CHECK(models.front().materials[material].found == viewer_test_cache::kBeastPaths[material]);
    }
    // Its own clips, the 7 actions of its cycle.
    CHECK(setup->viewer->Clips().size() == viewer_test_cache::kBeastClips);
    // Its 3 meshes, the hidden one too, and the texture of each.
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->textures.Count() == 3);

    // The Skeleton of the tests opens in its place: the monster goes back to the loader at once.
    OpenMonster(*setup, data, kBones);
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);
    WaitForTheModel(*setup);
    CHECK(setup->viewer->ModelName() == "Test Bones");
    CHECK(NamesOf(setup->viewer->FigureModels()) ==
          std::vector<std::string>{"models/test/skeleton.nxmodel", "models/test/bones.nxmodel"});

    // And a loose model in the place of that one.
    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    CHECK(setup->meshes.Count() == 0);
    WaitForTheModel(*setup);
    CHECK(NamesOf(setup->viewer->FigureModels()) == std::vector<std::string>{"models/test/model.nxmodel"});
}

TEST_CASE(
    "[0006-CA-10] in what the frame draws, the hidden mesh of the data is left out, the glow mesh is "
    "added with the strength of the data, and the light of the body is 0.5 plus that of the look level") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();

    // The beast hides its head, mesh 0, and adds its patch, mesh 1, with the strength 1, at the look level 0:
    // the patch and the body are drawn, in the order of the model, with the light 0.5 + 0.2.
    std::span<const render::MeshDraw> draws = DrawsOf(*setup, data, kBeast);
    const std::span<const asset_loading::LoadedModel> beast = setup->viewer->FigureModels();
    REQUIRE(beast.size() == 1);
    REQUIRE(beast.front().meshes.size() == 3);
    CHECK(setup->viewer->MeshStates().size() == 3);
    CHECK(std::vector<MeshState>(setup->viewer->MeshStates().begin(), setup->viewer->MeshStates().end()) ==
          std::vector<MeshState>{MeshState::LeftOut, MeshState::Glow, MeshState::Opaque});
    REQUIRE(draws.size() == 2);
    CHECK(draws[0].mesh == beast.front().meshes[1]);
    CHECK(draws[1].mesh == beast.front().meshes[2]);
    CheckGlow(draws[0], kLevel0Light);
    CheckOpaque(draws[1], kLevel0Light);
    for (const render::MeshDraw& draw : draws) {
        CHECK(draw.firstBone == 0);
    }

    // The elite beast, with the same model, hides and adds nothing, at the look level 1: 0.5 − 0.4.
    draws = DrawsOf(*setup, data, kEliteBeast);
    const std::span<const asset_loading::LoadedModel> elite = setup->viewer->FigureModels();
    REQUIRE(elite.size() == 1);
    REQUIRE(draws.size() == 3);
    REQUIRE(elite.front().meshes.size() == 3);
    for (std::size_t mesh = 0; mesh < draws.size(); ++mesh) {
        CAPTURE(mesh);
        CHECK(draws[mesh].mesh == elite.front().meshes[mesh]);
        CheckOpaque(draws[mesh], kLevel1Light);
    }

    // The queen beast adds its body, mesh 2, at the look level 3: 0.5 + 1.5 = 2.0 in the meshes that do not
    // glow, and 2.0 times the strength of its data in the glow; the engine cuts the light to 1 before the
    // factor of the direction.
    draws = DrawsOf(*setup, data, kQueenBeast);
    REQUIRE(draws.size() == 3);
    CheckOpaque(draws[0], kLevel3Light);
    CheckOpaque(draws[1], kLevel3Light);
    CheckGlow(draws[2], kLevel3Light * viewer_test_cache::kQueenGlowStrength);

    // The light of the object off, as L does, stays off for the monster, and the light of its body stays.
    setup->viewer->SetLightOn(false);
    RunFrame(*setup, kNoTime);
    CHECK_FALSE(setup->viewer->Scene().Draws().front().light.usesDirection);
    CheckGray(setup->viewer->Scene().Draws().front().light.color, kLevel3Light);
    setup->viewer->SetLightOn(true);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().Draws().front().light.usesDirection);

    // A loose model after them is lit as a monster of level 0, without the data of the monsters.
    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    WaitForTheModel(*setup);
    RunFrame(*setup, kNoTime);
    REQUIRE_FALSE(setup->viewer->Scene().Draws().empty());
    CheckGray(setup->viewer->Scene().Draws().front().light.color, mu::assets::kViewerBodyLight);
}

TEST_CASE("[0006-CA-08] the Skeleton is the model of the player and the parts of its body, with the textures "
          "of the folder of the body, drawn over the pose of the model of the player and lit as a monster") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenMonster(*setup, data, kBones);
    WaitForTheModel(*setup);

    // The model of the player first, with its textures in the folder of the player, and then the body, with
    // its textures in the folder of the body.
    const std::size_t skeletonLine =
        PlaceOf(*setup, LogLevel::Info,
                "loading the model test/skeleton, with its textures looked for in textures/player");
    const std::size_t bonesLine =
        PlaceOf(*setup, LogLevel::Info,
                "loading the model test/bones, with its textures looked for in textures/skill");
    REQUIRE(skeletonLine < setup->sink.Entries().size());
    REQUIRE(bonesLine < setup->sink.Entries().size());
    CHECK(skeletonLine < bonesLine);
    CHECK_FALSE(Mentions(*setup, "is not in the cache"));
    CHECK(HasLineAround(
        *setup, "loaded the monster Test Bones in ",
        " ms: 1 of 1 meshes of its 1 part drawn, 1 textures, 6 clips of the model test/skeleton"));
    const std::span<const asset_loading::LoadedModel> models = setup->viewer->FigureModels();
    REQUIRE(models.size() == 2);
    REQUIRE(models[1].materials.size() == 1);
    CHECK(models[1].materials[0].found == viewer_test_cache::kBonesPath);
    // The clips are those of the model of the player.
    CHECK(setup->viewer->Clips().size() == viewer_test_cache::kSkeletonClips);
    CHECK(setup->viewer->Clips().front().keyCount == 2);

    RunFrame(*setup, kNoTime);
    const render::SceneList& scene = setup->viewer->Scene();
    // The mesh of the body starts at the bones of the scene, the pose of the skeleton, its 4 bones: the
    // spine, on which the square of the body is, 1 above the root, where the clip of the skeleton puts it,
    // and not 3 above, where the clip of the body would.
    REQUIRE(scene.Draws().size() == 1);
    CHECK(scene.Draws()[0].mesh == models[1].meshes[0]);
    CHECK(scene.Draws()[0].firstBone == 0);
    REQUIRE(scene.Bones().size() == viewer_test_cache::kSkeletonBones);
    CHECK(PlaceOf(scene.Bones()[1]).z == doctest::Approx(1.0F));
    CHECK(PlaceOf(scene.Bones()[2]).z == doctest::Approx(1.8F));
    // Lit as a monster of the look level 0, and not as the own player.
    CheckOpaque(scene.Draws()[0], kLevel0Light);
}

TEST_CASE("[0006-CA-08] a monster model missing from the cache, or a part of a body that does not fit the "
          "skeleton, leaves the monster closed, with the reason, and the loose models still open") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenMonster(*setup, data, kLostBeast);
    WaitForTheLoading(*setup);

    const std::string missing = "could not read the model models/test/nobeast.nxmodel: the file "
                                "models/test/nobeast.nxmodel does not exist";
    CHECK_FALSE(setup->viewer->ModelShown());
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "Test Lost Beast");
    CHECK(setup->viewer->Failure()->reason == missing);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the monster Test Lost Beast: " + missing));
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);

    // CA-07: the body of the stray bones is a head on a bone that the skeleton does not have.
    OpenMonster(*setup, data, kStrayBones);
    WaitForTheLoading(*setup);
    const std::string stray = "the part test/strayhead does not fit the skeleton: vertex 0 of mesh 0 has its "
                              "position on bone 4 (\"tail\"), but the skeleton has 4 bones";
    CHECK_FALSE(setup->viewer->ModelShown());
    CHECK(setup->viewer->FigureModels().empty());
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "Test Stray Bones");
    CHECK(setup->viewer->Failure()->reason == stray);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the monster Test Stray Bones: " + stray));
    CHECK_FALSE(Mentions(*setup, "loaded the monster"));
    CHECK(HasLine(*setup, LogLevel::Info,
                  "loading the model test/strayhead, with its textures looked for in textures/skill"));
    // Every model of the monster went back to the loader. Only the checkerboard stays, which belongs to the
    // loader (Nexum/AssetLoading/ModelLoader.hpp): the texture of the head, body.jpg, is not in the folder of
    // the body, textures/skill.
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().Draws().empty());

    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    CHECK_FALSE(setup->viewer->Failure().has_value());
    WaitForTheModel(*setup);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().Draws().size() == 3);
}

TEST_CASE("[0006-CA-08] a monster that the data do not have is refused, with the reason, and changes "
          "nothing") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenMonster(*setup, data, kBeast);
    WaitForTheModel(*setup);

    CHECK(ErrorOf(setup->viewer->OpenMonster(data, viewer_test_cache::kTestMonsters)) ==
          "the data of the characters have 6 monsters, so there is no monster 6");
    CHECK(setup->viewer->ModelShown());
    CHECK_FALSE(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == "Test Beast");
    CHECK(setup->meshes.Count() == 3);
}
