// The tools of the model viewer of slice 5 (CA-10), as MuClient runs them in its window: the shell of the
// authoring tools over the screen of the viewer, with the Inspector and the panels Models, Animations and
// Controls, and each event given to the shell first, and to the viewer only when the shell lets it through;
// and the model framed in the center that the panels leave free (CA-15, the decision of the owner in T24).
// Since slice 6, also the panels Characters and Monsters, with the data of the characters or why there are
// none (CA-08); the tests of slice 5 run with the data of the tests (ViewerTestCache.hpp), as the window
// always has the panels (CA-13 of slice 6). The viewer of the tests (ViewerSetup.hpp) reads the cache of the
// tests of the viewer (ViewerTestCache.hpp) from memory and shows its model test/model; the shell draws into
// a target of the size of the scene of proof of the slice, in the default arrangement. Each event is followed
// by a frame, the tools first and then the viewer, as MuClient runs them, because ImGui takes the events at
// the start of its next frame.
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharactersPanel.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/MonstersPanel.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "ToolWindow.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace core = nexum::core;
namespace platform = nexum::platform;
using mu::viewer::ViewerAnswer;
using mu::viewer::ViewerTools;
using nexum::animation::ClipEnd;
using nexum::test_support::MemoryLogSink;
using platform::EventKind;
using platform::Key;
using viewer_shell::ButtonAt;
using viewer_shell::PointerAt;

using Setup = viewer_setup::Setup<MemoryLogSink>;

// The size of the scene of proof of slice 5. In its default arrangement, the left side takes 0.32 of the
// width, with Models, Characters and Monsters in tabs and Animations under them, the right side a fifth, with
// the Inspector, and the bottom a third of the height under the menu, with Controls: the middle of the scene
// stays free, and the pointer there reaches the viewer.
constexpr platform::PixelSize kTarget{.width = 1024, .height = 768};
constexpr core::Vec2 kOverScene{512.0F, 260.0F};
constexpr core::Vec2 kOverInspector{920.0F, 400.0F};
// How far a drag moves the pointer, in pixels.
constexpr core::Vec2 kDragMotion{30.0F, 0.0F};

[[nodiscard]] std::vector<viewer_test_cache::CacheFile> TestCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

// The pointer moved by `motion` from `from`, as the platform sends it while a drag goes on.
[[nodiscard]] platform::Event MoveBy(core::Vec2 from, core::Vec2 motion) {
    platform::Event event = PointerAt(core::Vec2{from.x + motion.x, from.y + motion.y});
    event.motion = motion;
    return event;
}

// A turn of the wheel by `steps`, with the pointer at `place`, as the platform sends it. The shell gives
// ImGui the place with the turn, and a place that changed would leave the turn for the frame after it.
[[nodiscard]] platform::Event WheelAt(core::Vec2 place, float steps) {
    platform::Event event = viewer_setup::WheelEvent(steps);
    event.pointer = place;
    return event;
}

[[nodiscard]] platform::Event KeyUp(Key key) {
    platform::Event event = viewer_setup::KeyEvent(key);
    event.kind = EventKind::KeyReleased;
    return event;
}

[[nodiscard]] platform::Event TextEvent(std::string_view text) {
    platform::Event event;
    event.kind = EventKind::TextTyped;
    REQUIRE(text.size() <= event.text.bytes.size());
    std::ranges::copy(text, event.text.bytes.begin());
    event.text.size = static_cast<std::uint8_t>(text.size());
    return event;
}

// The viewer of the tests with the cache of the tests of the viewer, and its tools, with the data of the
// characters `data`, or why there are none: by default, the data of the tests.
struct ToolsFixture {
    // The panels point to the data, so they go last.
    core::Result<mu::characters::CharactersData> characters;
    std::unique_ptr<Setup> setup;
    // The tools point to the viewer and give their textures back to its store, so they go first.
    std::unique_ptr<ViewerTools> tools;

    explicit ToolsFixture(
        core::Result<mu::characters::CharactersData> data = viewer_test_cache::TestCharactersData())
        : characters(std::move(data)),
          setup(viewer_setup::MakeSetupOf<MemoryLogSink>(TestCacheFiles(), std::chrono::milliseconds{0}, {})),
          tools(std::make_unique<ViewerTools>(*setup->viewer, *setup->workers, &setup->vfs, characters,
                                              setup->textures, setup->log)) {}

    [[nodiscard]] mu::viewer::ModelViewer& Viewer() const { return *setup->viewer; }

    // A frame as MuClient runs it: the tools first, then the viewer, without ticks, into the same target.
    void Frame() {
        const core::Result<void> drawn = tools->Frame(kTarget, viewer_shell::kShellFrame);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        const core::Result<void> framed =
            setup->viewer->Frame(viewer_setup::kNoTime, viewer_setup::kNoTime,
                                 nexum::render::TargetSize{.width = kTarget.width, .height = kTarget.height});
        REQUIRE_MESSAGE(framed.has_value(), (framed ? "" : framed.error().message));
    }

    // Gives an event to the tools, as MuClient gives them each input of its window, then a frame, in which
    // ImGui takes it. Returns what the viewer answered.
    ViewerAnswer Give(const platform::Event& event) {
        const ViewerAnswer answer = tools->OnEvent(event);
        Frame();
        return answer;
    }

    // A click of the left button at `place`, in pixels of the target.
    void Click(core::Vec2 place) {
        CHECK(Give(PointerAt(place)) == ViewerAnswer::Continue);
        CHECK(Give(ButtonAt(EventKind::MouseButtonPressed, place)) == ViewerAnswer::Continue);
        CHECK(Give(ButtonAt(EventKind::MouseButtonReleased, place)) == ViewerAnswer::Continue);
    }

    // A drag with the left button from `from`, by kDragMotion; gives where the pointer ends.
    core::Vec2 Drag(core::Vec2 from) {
        CHECK(Give(PointerAt(from)) == ViewerAnswer::Continue);
        CHECK(Give(ButtonAt(EventKind::MouseButtonPressed, from)) == ViewerAnswer::Continue);
        CHECK(Give(MoveBy(from, kDragMotion)) == ViewerAnswer::Continue);
        const core::Vec2 to{from.x + kDragMotion.x, from.y + kDragMotion.y};
        CHECK(Give(ButtonAt(EventKind::MouseButtonReleased, to)) == ViewerAnswer::Continue);
        return to;
    }

    // A key pressed and let go.
    void Press(Key key) {
        CHECK(Give(viewer_setup::KeyEvent(key)) == ViewerAnswer::Continue);
        CHECK(Give(KeyUp(key)) == ViewerAnswer::Continue);
    }

    // Opens test/model, and frames until it is shown and the list of the models is there, and the shell
    // settled.
    void ShowTheModel() {
        const core::Result<void> opened = Viewer().Open(viewer_test_cache::kModelName);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        const nexum::time::MonotonicClock clock;
        while ((Viewer().Loading() || tools->List().State() == mu::viewer::ModelListState::Reading) &&
               clock.Elapsed() < viewer_setup::kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(Viewer().ModelShown());
        REQUIRE(tools->List().State() == mu::viewer::ModelListState::Listed);
        for (int frame = 0; frame < viewer_shell::kSettledFrames; ++frame) {
            Frame();
        }
        REQUIRE(Viewer().Camera() != nullptr);
    }

    // The view of the last frame of the viewer, which follows its camera.
    [[nodiscard]] core::Mat4 View() const { return Viewer().Scene().ViewProjection(); }
};

} // namespace

TEST_CASE(
    "the tools of the viewer open the Inspector and the panels Models, Characters, Monsters, Animations "
    "and Controls, draw over the scene and give their textures back to the store") {
    ToolsFixture fixture;
    fixture.ShowTheModel();
    for (const std::string_view panel :
         {"Inspector", "Models", "Characters", "Monsters", "Animations", "Controls"}) {
        CAPTURE(panel);
        CHECK(fixture.tools->Shell().IsPanelOpen(panel));
    }
    const std::span<const nexum::render::OverlayCommand> commands = fixture.tools->Overlay().Commands();
    REQUIRE_FALSE(commands.empty());
    std::vector<nexum::render::TextureHandle> guiTextures;
    for (const nexum::render::OverlayCommand& command : commands) {
        CHECK(fixture.setup->textures.SizeOf(command.texture).has_value());
        guiTextures.push_back(command.texture);
    }

    // The textures of ImGui leave the store with the tools, and those of the model stay.
    fixture.tools.reset();
    for (const nexum::render::TextureHandle texture : guiTextures) {
        CHECK_FALSE(fixture.setup->textures.SizeOf(texture).has_value());
    }
    const nexum::asset_loading::LoadedModel* const shown = fixture.Viewer().Shown();
    REQUIRE(shown != nullptr);
    REQUIRE_FALSE(shown->textures.empty());
    CHECK(fixture.setup->textures.SizeOf(shown->textures.front()).has_value());
}

TEST_CASE("[0006-CA-08] the tools have the panels Personagens and Monstros, with the data of the characters, "
          "which they open, and with why there are none") {
    // Without the data, the panels are there too, to say why (ViewerFigurePanelsTest.cpp).
    {
        ToolsFixture fixture(core::MakeError("could not read characters.json: the file is not there"));
        fixture.ShowTheModel();
        for (const std::string_view panel :
             {"Inspector", "Models", "Characters", "Monsters", "Animations", "Controls"}) {
            CAPTURE(panel);
            CHECK(fixture.tools->Shell().IsPanelOpen(panel));
        }
    }
    ToolsFixture fixture;
    fixture.ShowTheModel();
    for (const std::string_view panel :
         {"Inspector", "Models", "Characters", "Monsters", "Animations", "Controls"}) {
        CAPTURE(panel);
        CHECK(fixture.tools->Shell().IsPanelOpen(panel));
    }

    // The panels open the figures of the data in the viewer of the tools, in place of the model, and choose
    // them for the Inspector (since T25 of slice 6), as the panel Models chooses a model: with the kind of a
    // model, whose inspector shows the figure of the viewer, and their places as the values.
    fixture.tools->Monsters().Choose(viewer_test_cache::kBeast);
    CHECK(fixture.Viewer().ModelName() == "Test Beast");
    const std::optional<nexum::authoring::Selected> monster = fixture.tools->Shell().Choice().Current();
    REQUIRE(monster.has_value());
    CHECK(monster->value == viewer_test_cache::kBeast);
    fixture.tools->Characters().Choose(mu::viewer::FormPlace{.characterClass = 1, .form = 0});
    CHECK(fixture.Viewer().ModelName() == "Test Pulse");
    CHECK(fixture.Viewer().Kind() == mu::viewer::FigureKind::Character);
    const std::optional<nexum::authoring::Selected> character = fixture.tools->Shell().Choice().Current();
    REQUIRE(character.has_value());
    // The line of the form, after the 3 forms of the first class.
    CHECK(character->value == 3);
    fixture.tools->ChooseModelOfViewer();
    const std::optional<nexum::authoring::Selected> model = fixture.tools->Shell().Choice().Current();
    REQUIRE(model.has_value());
    CHECK(monster->kind == model->kind);
    CHECK(character->kind == model->kind);
    const nexum::time::MonotonicClock clock;
    while (fixture.Viewer().Loading() && clock.Elapsed() < viewer_setup::kPatience) {
        fixture.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(fixture.Viewer().ModelShown());
    CHECK(fixture.tools->Characters().Marked() ==
          std::optional<mu::viewer::FormPlace>{mu::viewer::FormPlace{.characterClass = 1, .form = 0}});
}

TEST_CASE(
    "[0005-CA-10] over a panel, a drag and the wheel do not move the camera, and over the scene they do") {
    ToolsFixture fixture;
    fixture.ShowTheModel();
    const core::Mat4 start = fixture.View();
    const float distance = fixture.Viewer().Camera()->Distance();

    // Over the Inspector, the shell keeps the drag and the wheel.
    const core::Vec2 overInspector = fixture.Drag(kOverInspector);
    CHECK(fixture.View() == start);
    CHECK(fixture.Give(WheelAt(overInspector, 1.0F)) == ViewerAnswer::Continue);
    CHECK(fixture.Viewer().Camera()->Distance() == distance);

    // Over the scene, they reach the viewer, as in slice 4.
    const core::Vec2 overScene = fixture.Drag(kOverScene);
    CHECK(fixture.View() != start);
    CHECK(fixture.Give(WheelAt(overScene, 1.0F)) == ViewerAnswer::Continue);
    CHECK(fixture.Viewer().Camera()->Distance() == doctest::Approx(distance * 0.9F));
}

TEST_CASE(
    "[0005-CA-10] a drag that starts over the scene goes on over a panel, and ends when the button goes up "
    "there") {
    ToolsFixture fixture;
    fixture.ShowTheModel();
    const core::Mat4 start = fixture.View();
    CHECK(fixture.Give(PointerAt(kOverScene)) == ViewerAnswer::Continue);
    CHECK(fixture.Give(ButtonAt(EventKind::MouseButtonPressed, kOverScene)) == ViewerAnswer::Continue);

    // With the button held, the pointer goes over the Inspector, and the camera turns with it.
    const core::Vec2 toInspector{kOverInspector.x - kOverScene.x, kOverInspector.y - kOverScene.y};
    CHECK(fixture.Give(MoveBy(kOverScene, toInspector)) == ViewerAnswer::Continue);
    const core::Mat4 turned = fixture.View();
    CHECK(turned != start);

    // The button goes up over the Inspector and still reaches the viewer, so the drag ends: back over the
    // scene, the pointer turns nothing.
    CHECK(fixture.Give(ButtonAt(EventKind::MouseButtonReleased, kOverInspector)) == ViewerAnswer::Continue);
    CHECK(fixture.Give(PointerAt(kOverScene)) == ViewerAnswer::Continue);
    CHECK(fixture.Give(MoveBy(kOverScene, kDragMotion)) == ViewerAnswer::Continue);
    CHECK(fixture.View() == turned);
}

TEST_CASE("[0005-CA-10] with the search of the panel Models active, the keys type in it and run no shortcut "
          "of the viewer") {
    ToolsFixture fixture;
    fixture.ShowTheModel();
    auto window = platform::Window::Open(
        fixture.setup->video,
        platform::WindowOptions{.title = "Nexum tools test", .width = 320, .height = 240, .hidden = true});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));

    // The window of MuClient follows the field of text of the tools with this piece
    // (App/Private/ToolWindow.hpp).
    mu::app::TextInputFollower textInput;

    // No field of text is active: the window takes no text, and the keys run the shortcuts.
    REQUIRE(textInput.Follow(fixture.tools->Shell(), *window).has_value());
    CHECK_FALSE(window->IsTakingText());
    fixture.Press(Key::E);
    CHECK(fixture.Viewer().End() == ClipEnd::StopAtEnd);

    // A click in the search gives it the keyboard, and the window takes text.
    const std::optional<core::Vec2> search = fixture.tools->Models().SearchMiddle();
    REQUIRE(search.has_value());
    fixture.Click(*search);
    REQUIRE(textInput.Follow(fixture.tools->Shell(), *window).has_value());
    CHECK(window->IsTakingText());

    // The keys of the shortcuts reach the search, and not the viewer.
    for (const Key key : {Key::Space, Key::E, Key::L, Key::Equals}) {
        fixture.Press(key);
    }
    CHECK_FALSE(fixture.Viewer().Paused());
    CHECK(fixture.Viewer().End() == ClipEnd::StopAtEnd);
    CHECK(fixture.Viewer().LightOn());
    CHECK(fixture.Viewer().SpeedSteps() == mu::viewer::kStartSpeedSteps);
    // The text typed goes to the search, which filters the list.
    CHECK(fixture.Give(TextEvent("Model")) == ViewerAnswer::Continue);
    CHECK(fixture.tools->Models().SearchText() == "Model");
    CHECK(fixture.tools->Models().Shown().size() == 1);

    // Esc leaves the search, and does not close the viewer; the window stops taking text.
    CHECK(fixture.Give(viewer_setup::KeyEvent(Key::Escape)) == ViewerAnswer::Continue);
    CHECK(fixture.Give(KeyUp(Key::Escape)) == ViewerAnswer::Continue);
    REQUIRE(textInput.Follow(fixture.tools->Shell(), *window).has_value());
    CHECK_FALSE(window->IsTakingText());

    // Outside the field, the keys run the shortcuts again, as in slice 4.
    fixture.Press(Key::E);
    CHECK(fixture.Viewer().End() == ClipEnd::Repeat);
    CHECK(fixture.Give(viewer_setup::KeyEvent(Key::Escape)) == ViewerAnswer::Close);
}

TEST_CASE(
    "[0005-CA-15] with the panels open, the viewer frames the model in the center that no panel covers") {
    ToolsFixture fixture;
    fixture.ShowTheModel();
    const std::optional<nexum::render::ClipRect> area = fixture.tools->Shell().SceneArea();
    REQUIRE(area.has_value());
    // Between the panels: away from the edges of the target, under the menu and above the bottom panel.
    CHECK(area->x > 0);
    CHECK(area->y > 0);
    CHECK(area->x + area->width < static_cast<std::int32_t>(kTarget.width));
    CHECK(area->y + area->height < static_cast<std::int32_t>(kTarget.height));
    CHECK(fixture.Viewer().SceneArea() == area);

    // The center of the model lands in the middle of the area, in pixels of the target.
    const core::Vec3 middle = core::ProjectPoint(fixture.View(), fixture.Viewer().Camera()->Center());
    const float column = (middle.x + 1.0F) * 0.5F * static_cast<float>(kTarget.width);
    const float row = (1.0F - middle.y) * 0.5F * static_cast<float>(kTarget.height);
    CHECK(column == doctest::Approx(static_cast<float>(area->x) + (static_cast<float>(area->width) / 2.0F))
                        .epsilon(0.001));
    CHECK(row == doctest::Approx(static_cast<float>(area->y) + (static_cast<float>(area->height) / 2.0F))
                     .epsilon(0.001));
}
