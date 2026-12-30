// The character of the model viewer (CA-07 and CA-08 of slice 6): the model of the player and the 5 parts of
// a form, loaded in a queue, the model of the player first and then the parts in the order the original draws
// them (the spec of the animations of the knowledge center, section 9: the boots, the gloves, the pants, the
// armor and the head), with their textures in the folder of the player that the data give; the pose of the
// model of the player as the bones of the scene, and each mesh of each part drawn with them, each vertex with
// the bone of the same index; a part that does not fit the skeleton (nexum::animation::CheckPartFits) and a
// part that the cache does not have, which leave the character closed, with the reason, and the loose models
// still opening. The character is lit as the own player, with the glow of the hair pulsing by the ticks
// (CA-10 of slice 6). The effect is seen where the criteria say: the scene of a frame, the stores of the GPU,
// the failure that the panels read and the log. The character of the tests is the Nexum's own, in the cache
// of the tests of the viewer (ViewerTestCache.hpp); the figure of each form of the data file of the
// repository is checked without the GPU.
#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharacterFigure.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "RepositoryCharacters.hpp"
#include "ViewerSetup.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace asset_loading = nexum::asset_loading;
namespace assets = nexum::assets;
namespace core = nexum::core;
namespace render = nexum::render;
using mu::characters::BodyPart;
using mu::characters::CharactersData;
using mu::viewer::FigureKind;
using mu::viewer::FigureModel;
using mu::viewer::FigureRequest;
using nexum::debug::LogLevel;
using nexum::time::Seconds;
using viewer_setup::kNoTime;
using viewer_setup::RunFrame;
using viewer_setup::WaitForTheLoading;
using viewer_setup::WaitForTheModel;

using Sink = nexum::test_support::MemoryLogSink;
using Setup = viewer_setup::Setup<Sink>;

// The places of the classes and of the forms in the data of the tests
// (viewer_test_cache::TestCharactersData).
constexpr std::size_t kPlainClass = 0;
constexpr std::size_t kPulseClass = 1;
constexpr std::size_t kPlainForm = 0;
constexpr std::size_t kStrayForm = 1;
constexpr std::size_t kBareForm = 2;

// The folder of textures that the viewer was given (--textures), which a character does not use.
constexpr std::string_view kViewerTextures = "textures/other";

// The paths in the cache of the models of the plain form, in the order they load: the skeleton, then the
// parts in the order they are drawn.
[[nodiscard]] std::vector<std::string> PlainPaths() {
    return {"models/test/skeleton.nxmodel", "models/test/boots.nxmodel", "models/test/gloves.nxmodel",
            "models/test/pants.nxmodel",    "models/test/armor.nxmodel", "models/test/head.nxmodel"};
}

// A viewer without a figure, over the cache of the tests of the viewer, with the character, given the folder
// of textures kViewerTextures. The reading of each model waits `delay`.
[[nodiscard]] std::unique_ptr<Setup> MakeSetup(std::chrono::milliseconds delay = std::chrono::milliseconds{
                                                   0}) {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return viewer_setup::MakeSetupOf<Sink>(std::move(*files), delay, {std::string(kViewerTextures)});
}

void OpenCharacter(Setup& setup, const CharactersData& data, std::size_t characterClass, std::size_t form) {
    const auto opened = setup.viewer->OpenCharacter(data, characterClass, form);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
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

// The place of the bone of the palette, from the rows of its matrix.
[[nodiscard]] core::Vec3 PlaceOf(const render::PaletteBone& bone) {
    return core::Vec3{bone.rows[3], bone.rows[7], bone.rows[11]};
}

// The models of the form `form` of the class `id` of the data of the repository, in the order of BodyPart.
[[nodiscard]] std::array<std::string, mu::characters::kBodyPartCount>
PartsOf(const CharactersData& data, std::string_view id, std::size_t form) {
    return data.classes[repository_characters::ClassIndex(data, id)].forms[form].parts;
}

} // namespace

TEST_CASE(
    "[0006-CA-08] the figure of a form is the model of the player and its 5 parts, in the order they are "
    "drawn, with the textures of the folder of the player") {
    const CharactersData data = repository_characters::RepositoryData();
    const std::size_t knight = repository_characters::ClassIndex(data, "dark-knight");
    // The example of the plan: the Dark Knight in its three forms.
    const std::array<std::string_view, 3> suffixes{"02", "202", "302"};
    const std::array<std::string_view, 3> names{"Dark Knight", "Blade Knight", "Blade Master"};
    for (std::size_t form = 0; form < suffixes.size(); ++form) {
        CAPTURE(form);
        auto figure = mu::viewer::CharacterFigure(data, knight, form);
        REQUIRE_MESSAGE(figure.has_value(), (figure ? "" : figure.error().message));
        const std::string suffix(suffixes[form]);
        CHECK(figure->name == names[form]);
        CHECK(figure->kind == FigureKind::Character);
        CHECK(NamesOf(*figure) ==
              std::vector<std::string>{"player/player", "player/bootclass" + suffix,
                                       "player/gloveclass" + suffix, "player/pantclass" + suffix,
                                       "player/armorclass" + suffix, "player/helmclass" + suffix});
        for (const FigureModel& model : figure->models) {
            CHECK(model.textureFolders == std::vector<std::string>{"textures/player"});
        }
    }
    // Every form of every class: the model of the player, then the boots, the gloves, the pants, the armor
    // and the head of the form.
    for (std::size_t characterClass = 0; characterClass < data.classes.size(); ++characterClass) {
        for (std::size_t form = 0; form < data.classes[characterClass].forms.size(); ++form) {
            CAPTURE(characterClass);
            CAPTURE(form);
            const auto parts = PartsOf(data, data.classes[characterClass].id, form);
            auto figure = mu::viewer::CharacterFigure(data, characterClass, form);
            REQUIRE(figure.has_value());
            CHECK(NamesOf(*figure) == std::vector<std::string>{
                                          data.player.model, parts[static_cast<std::size_t>(BodyPart::Boots)],
                                          parts[static_cast<std::size_t>(BodyPart::Gloves)],
                                          parts[static_cast<std::size_t>(BodyPart::Pants)],
                                          parts[static_cast<std::size_t>(BodyPart::Armor)],
                                          parts[static_cast<std::size_t>(BodyPart::Head)]});
        }
    }

    // A class or a form that the data do not have.
    const std::size_t classes = data.classes.size();
    auto noClass = mu::viewer::CharacterFigure(data, classes, 0);
    REQUIRE_FALSE(noClass.has_value());
    CHECK(noClass.error().message == "the data of the characters have " + std::to_string(classes) +
                                         " classes, so there is no class " + std::to_string(classes));
    auto noForm = mu::viewer::CharacterFigure(data, knight, 3);
    REQUIRE_FALSE(noForm.has_value());
    CHECK(noForm.error().message == "the class dark-knight has 3 forms, so there is no form 3");
}

TEST_CASE("[0006-CA-08] a character loads in a queue, the model of the player first and then the parts in "
          "the order they are drawn, with the textures of the folder of the player, and opens in place of "
          "the figure before") {
    auto setup = MakeSetup(std::chrono::milliseconds{10});
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPlainClass, kPlainForm);
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == "Test Plain");
    WaitForTheModel(*setup);

    // One after the other, each with its textures in the folder of the player, and not in the folder that the
    // viewer was given, which only the loose models use.
    const std::array<std::string_view, 6> order{"test/skeleton", "test/boots", "test/gloves",
                                                "test/pants",    "test/armor", "test/head"};
    std::size_t before = 0;
    for (std::size_t place = 0; place < order.size(); ++place) {
        const std::string model(order[place]);
        CAPTURE(model);
        const std::size_t line =
            PlaceOf(*setup, LogLevel::Info,
                    "loading the model " + model + ", with its textures looked for in textures/player");
        REQUIRE(line < setup->sink.Entries().size());
        CHECK((place == 0 || before < line));
        before = line;
    }
    CHECK_FALSE(Mentions(*setup, "textures/other"));
    CHECK_FALSE(Mentions(*setup, "is not in the cache"));
    CHECK(HasLineAround(
        *setup, "loaded the character Test Plain in ",
        " ms: 6 of 6 meshes of its 5 parts drawn, 6 textures, 6 clips of the model test/skeleton"));
    CHECK_FALSE(setup->viewer->Failure().has_value());

    const std::span<const asset_loading::LoadedModel> models = setup->viewer->FigureModels();
    CHECK(NamesOf(models) == PlainPaths());
    REQUIRE(models.size() == PlainPaths().size());
    for (std::size_t part = 1; part < models.size(); ++part) {
        CAPTURE(models[part].name);
        CHECK(models[part].materials[0].found == viewer_test_cache::kBodyPath);
    }
    REQUIRE(models.back().materials.size() == 2);
    CHECK(models.back().materials[1].found == viewer_test_cache::kHairPath);
    // The clips are those of the model of the player.
    CHECK(setup->viewer->Clips().size() == viewer_test_cache::kSkeletonClips);
    CHECK(setup->viewer->Clips().front().keyCount == 2);
    // The 6 meshes of the parts, and a texture of each part: the body in each, and the hair in the head.
    CHECK(setup->meshes.Count() == 6);
    CHECK(setup->textures.Count() == 6);

    // A loose model opens in its place: the character goes back to the loader at once.
    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);
    WaitForTheModel(*setup);
    CHECK(setup->viewer->ModelName() == viewer_test_cache::kModelName);
    CHECK(NamesOf(setup->viewer->FigureModels()) == std::vector<std::string>{"models/test/model.nxmodel"});
}

TEST_CASE(
    "[0006-CA-07] a character is drawn with the skeleton and the clips of the model of the player and the "
    "meshes of its parts, each vertex with the bone of the same index of the pose") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPlainClass, kPlainForm);
    WaitForTheModel(*setup);
    RunFrame(*setup, kNoTime);

    const render::SceneList& scene = setup->viewer->Scene();
    const std::span<const asset_loading::LoadedModel> models = setup->viewer->FigureModels();
    REQUIRE(models.size() == PlainPaths().size());
    // Each mesh of each part, in the order the parts are drawn: the boots, the gloves, the pants, the armor
    // and the face and the hair of the head.
    std::vector<render::MeshHandle> expected;
    for (std::size_t part = 1; part < models.size(); ++part) {
        for (const render::MeshHandle mesh : models[part].meshes) {
            expected.push_back(mesh);
        }
    }
    REQUIRE(scene.Draws().size() == expected.size());
    REQUIRE(expected.size() == 6);
    // The bones of the scene are the pose of the skeleton, its 4 bones, and every mesh starts at them, so the
    // bone b of each vertex is the bone b of that pose.
    REQUIRE(scene.Bones().size() == viewer_test_cache::kSkeletonBones);
    for (std::size_t draw = 0; draw < expected.size(); ++draw) {
        CAPTURE(draw);
        CHECK(scene.Draws()[draw].mesh == expected[draw]);
        CHECK(scene.Draws()[draw].firstBone == 0);
    }
    // Where the clip of the skeleton puts the bones (the root at 0, the spine 1 above it and the head 0.8
    // above the spine), and not where the clip of each part would put them.
    const auto place = [&scene](std::size_t bone) { return PlaceOf(scene.Bones()[bone]); };
    CHECK(place(0).z == doctest::Approx(0.0F));
    CHECK(place(1).z == doctest::Approx(1.0F));
    CHECK(place(2).z == doctest::Approx(1.8F));
    for (std::size_t bone = 0; bone < 3; ++bone) {
        CAPTURE(bone);
        CHECK(place(bone).x == doctest::Approx(0.0F));
        CHECK(place(bone).y == doctest::Approx(0.0F));
    }
}

TEST_CASE("[0006-CA-07] a part that does not fit the skeleton leaves the character closed, with the reason, "
          "and the loose models still open") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPlainClass, kStrayForm);
    WaitForTheLoading(*setup);

    const std::string reason =
        "the part test/strayhead does not fit the skeleton: vertex 0 of mesh 0 has its "
        "position on bone 4 (\"tail\"), but the skeleton has 4 bones";
    CHECK_FALSE(setup->viewer->ModelShown());
    CHECK(setup->viewer->FigureModels().empty());
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "Test Stray");
    CHECK(setup->viewer->Failure()->reason == reason);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the character Test Stray: " + reason));
    CHECK_FALSE(Mentions(*setup, "loaded the character"));
    // Every model of the character went back to the loader, and the frame draws only the background.
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().Draws().empty());

    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    CHECK_FALSE(setup->viewer->Failure().has_value());
    WaitForTheModel(*setup);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().Draws().size() == 3);
}

TEST_CASE(
    "[0006-CA-08] a part missing from the cache leaves the character closed, with the reason, and gives back "
    "what was loaded") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPlainClass, kBareForm);
    WaitForTheLoading(*setup);

    const std::string reason = "could not read the model models/test/nopants.nxmodel: the file "
                               "models/test/nopants.nxmodel does not exist";
    CHECK_FALSE(setup->viewer->ModelShown());
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "Test Bare");
    CHECK(setup->viewer->Failure()->reason == reason);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the character Test Bare: " + reason));
    // The skeleton, the boots and the gloves had loaded, and went back; the armor and the head never load.
    CHECK(Mentions(*setup, "loading the model test/gloves"));
    CHECK_FALSE(Mentions(*setup, "loading the model test/armor"));
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);

    REQUIRE(setup->viewer->Open(viewer_test_cache::kModelName).has_value());
    WaitForTheModel(*setup);
    CHECK_FALSE(setup->viewer->Failure().has_value());
}

TEST_CASE("[0006-CA-08] a class or a form that the data do not have is refused, with the reason, and changes "
          "nothing") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPlainClass, kPlainForm);
    WaitForTheModel(*setup);

    CHECK(ErrorOf(setup->viewer->OpenCharacter(data, 2, 0)) ==
          "the data of the characters have 2 classes, so there is no class 2");
    CHECK(ErrorOf(setup->viewer->OpenCharacter(data, kPulseClass, 1)) ==
          "the class test-pulse has 1 form, so there is no form 1");
    CHECK(setup->viewer->ModelShown());
    CHECK_FALSE(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == "Test Plain");
    CHECK(setup->meshes.Count() == 6);
}

TEST_CASE("[0006-CA-10] a character is lit as the own player, and the glow of the hair pulses with the ticks "
          "and the part of the frame") {
    auto setup = MakeSetup();
    const CharactersData data = viewer_test_cache::TestCharactersData();
    OpenCharacter(*setup, data, kPulseClass, kPlainForm);
    WaitForTheModel(*setup);
    // The hair, the last mesh drawn, glows; the others are opaque.
    REQUIRE(setup->viewer->MeshStates().size() == 6);
    CHECK(setup->viewer->MeshStates().back() == mu::assets::MeshState::Glow);
    CHECK(setup->viewer->MeshStates().front() == mu::assets::MeshState::Opaque);

    // 25 ticks, 5 in each frame, and then half of a tick: t = 25 × 40 + 20 = 1020 ms.
    for (int frame = 0; frame < 5; ++frame) {
        RunFrame(*setup, Seconds{0.2});
    }
    RunFrame(*setup, Seconds{0.02});
    REQUIRE(setup->viewer->Ticks().ElapsedTicks() == 25);
    const float strength = static_cast<float>(0.7 + (0.1 * std::sin(0.001 * 1020.0)));
    const std::span<const render::MeshDraw> draws = setup->viewer->Scene().Draws();
    REQUIRE(draws.size() == 6);
    for (std::size_t draw = 0; draw + 1 < draws.size(); ++draw) {
        CAPTURE(draw);
        CHECK(draws[draw].light.color == core::Vec3{1.0F, 1.0F, 1.0F});
        CHECK(draws[draw].light.usesDirection);
    }
    CHECK(draws.back().light.color.x == doctest::Approx(strength));
    CHECK(draws.back().light.color.y == doctest::Approx(strength));
    CHECK(draws.back().light.color.z == doctest::Approx(strength));
    CHECK_FALSE(draws.back().light.usesDirection);

    // The light of the object off, as L does, stays off for the character.
    setup->viewer->SetLightOn(false);
    RunFrame(*setup, kNoTime);
    CHECK_FALSE(setup->viewer->Scene().Draws().front().light.usesDirection);
    CHECK(setup->viewer->Scene().Draws().front().light.color == core::Vec3{1.0F, 1.0F, 1.0F});

    // A class whose hair does not pulse glows with the strength 1.
    OpenCharacter(*setup, data, kPlainClass, kPlainForm);
    WaitForTheModel(*setup);
    RunFrame(*setup, Seconds{0.02});
    CHECK(setup->viewer->Scene().Draws().back().light.color == core::Vec3{1.0F, 1.0F, 1.0F});
}
