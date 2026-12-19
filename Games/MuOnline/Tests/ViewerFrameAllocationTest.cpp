// CA-17 of slice 4: once the model is shown and plays, the frames of the model viewer ask for no memory
// (INV-13), counting also what SDL asks for. Like those of the foundation screen (FrameAllocationTest.cpp),
// the frames are drawn without a window. Since slice 5, the window of MuClient gets its title once, before
// the first frame, so the frames do not give SDL a title to copy (CA-13 of slice 5).
// CA-14 of slice 5: the frames of MuClient in the authoring mode, with the tools of the viewer over its scene
// (ViewerTools.hpp), their four panels open and the model playing, ask for no memory either, counting also
// what ImGui asks for, which goes through new (Engine/Authoring).
// CA-12 of slice 6: nor do they with the data of the characters, the six panels of the tools open, and a
// character of 5 parts, or a monster with a glowing mesh, opened by its panel and playing its states, which
// the panels Animations and Controls show and the Inspector shows with the figure and with a state.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/FigureStates.hpp"
#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/CharactersPanel.hpp"
#include "Mu/Viewer/ControlsPanel.hpp"
#include "Mu/Viewer/ModelInspector.hpp"
#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Mu/Viewer/MonstersPanel.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace assets = nexum::assets;
namespace platform = nexum::platform;
using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using mu::viewer::ModelViewer;
using nexum::time::Seconds;
using viewer_setup::Corner;

constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 1000;

// The frame times of the frame tests of the foundation screen, whose file has the first copy: frames with no
// tick, with one tick and with several, and one of 250 ms whose time above 5 ticks is dropped. 1000 frames
// are about 60 seconds, with a report of the ticks in the log every 5 seconds.
constexpr std::array<double, 8> kFrameTimes{0.016, 0.017, 0.033, 0.008, 0.041, 0.1, 0.25, 0.0167};

// A log output that keeps nothing but the number of messages, so that writing to the log asks for no memory.
// The frame tests of the foundation screen have the first copy of this; this is the second.
class CountingLogSink final : public nexum::debug::LogSink {
public:
    void Write(const nexum::debug::LogRecord& /*record*/) noexcept override { ++m_messages; }

    [[nodiscard]] std::uint64_t Messages() const noexcept { return m_messages; }

private:
    std::uint64_t m_messages = 0;
};

using Setup = viewer_setup::Setup<CountingLogSink>;

// The model of the screen tests, with a glowing triangle in front of the square, which takes a pipeline of
// its own: the square with its texture, the triangle with the checkerboard and the glowing one are drawn.
constexpr std::size_t kDrawnMeshes = 3;

[[nodiscard]] assets::Model FrameModel() {
    assets::Model model = viewer_setup::TestModel();
    model.materials.push_back(
        assets::ModelMaterial{.texture = "skin.jpg", .tags = mu::assets::kMaterialMayGlow});
    assets::ModelMesh glow;
    glow.material = static_cast<std::uint16_t>(model.materials.size() - 1);
    glow.vertices = {Corner(0.5F, -0.02F, 1.5F), Corner(1.0F, -0.02F, 1.5F), Corner(0.5F, -0.02F, 2.0F)};
    glow.indices = {0, 1, 2};
    model.meshes.push_back(glow);
    return model;
}

// What a person does with the viewer, one event every kEventPeriod frames, in this order and again: the
// other two clips, for one period each (the second has no keys and shows the reference pose, the third has 1
// key), and back to the first; the camera turned by dragging, nearer, farther and back where it started; the
// end of the clip and the light, each switched and back; a faster clip and back; and the pause, with a tick
// by the point.
constexpr int kEventPeriod = 25;
constexpr std::size_t kEventCount = 18;

[[nodiscard]] std::array<platform::Event, kEventCount> PersonEvents() {
    using platform::EventKind;
    using platform::Key;
    using viewer_setup::KeyEvent;
    return {KeyEvent(Key::Right),
            KeyEvent(Key::Right),
            KeyEvent(Key::Right),
            viewer_setup::MouseEvent(EventKind::MouseButtonPressed),
            viewer_setup::MoveEvent(nexum::core::Vec2{12.0F, -4.0F}),
            viewer_setup::MouseEvent(EventKind::MouseButtonReleased),
            viewer_setup::WheelEvent(1.0F),
            viewer_setup::WheelEvent(-1.0F),
            KeyEvent(Key::Home),
            KeyEvent(Key::E),
            KeyEvent(Key::E),
            KeyEvent(Key::L),
            KeyEvent(Key::L),
            KeyEvent(Key::Equals),
            KeyEvent(Key::KeypadMinus),
            KeyEvent(Key::Space),
            KeyEvent(Key::Period),
            KeyEvent(Key::Space)};
}

// The frames of the viewer, each one complete: the events of the person, the frame of the screen and its
// drawing without a window, which the frame of MuClient presents to its window instead.
class ViewerFrames {
public:
    ViewerFrames(ModelViewer& viewer, nexum::render::OffscreenTarget& target,
                 const nexum::render::MeshStore& meshes, const nexum::render::TextureStore& textures)
        : m_viewer(&viewer), m_target(&target), m_meshes(&meshes), m_textures(&textures),
          m_events(PersonEvents()) {}

    // Runs `count` frames and returns how many failed: a plain number, so that keeping it asks for no memory.
    [[nodiscard]] std::uint32_t Run(int count) {
        std::uint32_t failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            if (m_frames % kEventPeriod == 0) {
                const platform::Event& event = m_events[m_nextEvent];
                m_nextEvent = (m_nextEvent + 1) % m_events.size();
                if (m_viewer->OnEvent(event) != mu::viewer::ViewerAnswer::Continue) {
                    ++failed;
                }
            }
            const Seconds frameTime{kFrameTimes[m_nextTime]};
            m_nextTime = (m_nextTime + 1) % kFrameTimes.size();
            m_now += frameTime;
            const float frameBefore = m_viewer->Cursor().frame;
            const bool framed = m_viewer->Frame(m_now, frameTime, viewer_setup::kTarget).has_value() &&
                                m_target->DrawScene(m_viewer->Scene(), *m_meshes, *m_textures).has_value();
            if (!framed || m_viewer->Scene().Draws().size() != kDrawnMeshes) {
                ++failed;
            }
            if (m_viewer->Cursor().frame != frameBefore) {
                ++m_framesThatMoved;
            }
            m_clipsShown[m_viewer->Clip() % m_clipsShown.size()] = true;
            m_mostPipelines = std::max(m_mostPipelines, m_target->LastFrameStats().Total().pipelineChanges);
            ++m_frames;
        }
        return failed;
    }

    // The frames whose drawing showed the clip at another frame than the frame before.
    [[nodiscard]] std::uint64_t FramesThatMoved() const noexcept { return m_framesThatMoved; }
    // Whether each clip of the model was shown.
    [[nodiscard]] bool ShowedEveryClip() const noexcept {
        return m_clipsShown[0] && m_clipsShown[1] && m_clipsShown[2];
    }
    // The most pipelines a frame bound.
    [[nodiscard]] std::uint32_t MostPipelines() const noexcept { return m_mostPipelines; }

private:
    ModelViewer* m_viewer;
    nexum::render::OffscreenTarget* m_target;
    const nexum::render::MeshStore* m_meshes;
    const nexum::render::TextureStore* m_textures;
    std::array<platform::Event, kEventCount> m_events;
    std::size_t m_nextEvent = 0;
    Seconds m_now{0.0};
    std::size_t m_nextTime = 0;
    std::uint64_t m_frames = 0;
    std::uint64_t m_framesThatMoved = 0;
    std::array<bool, 3> m_clipsShown{};
    std::uint32_t m_mostPipelines = 0;
};

} // namespace

// The counter sees the requests made through new and through the memory functions of SDL on the thread of the
// frame (the control is the last test case of FrameAllocationTest.cpp, in the same program). The workers have
// read the model before the measured frames, and what they ask for is not counted.
TEST_CASE(
    "[0004-CA-17] after 3 frames of warm-up, 1000 frames of the viewer playing a model ask for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    auto setup = viewer_setup::MakeSetup<CountingLogSink>(viewer_setup::BytesOf(FrameModel()));
    viewer_setup::WaitForTheModel(*setup);
    auto target = nexum::render::OffscreenTarget::Create(setup->device, viewer_setup::kTarget);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    ViewerFrames loop(*setup->viewer, *target, setup->meshes, setup->textures);
    // The warm-up starts after the GPU has run everything, so that its frames bring the lists of SDL to their
    // final size (GpuDevice::WaitForIdle).
    REQUIRE(setup->device.WaitForIdle().has_value());
    REQUIRE(loop.Run(kWarmUpFrames) == 0);

    const std::uint64_t ticksBefore = setup->viewer->Ticks().ElapsedTicks();
    const std::uint64_t messagesBefore = setup->sink.Messages();
    const std::uint64_t movedBefore = loop.FramesThatMoved();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // The measured frames went through every part of the frame: more than a thousand ticks, the reports of
    // the ticks in the log, the clip moving in many frames, each clip of the model, and the two pipelines of
    // its meshes, opaque and glowing, in a frame.
    CHECK(setup->viewer->Ticks().ElapsedTicks() - ticksBefore > 1000);
    CHECK(setup->sink.Messages() - messagesBefore >= 10);
    CHECK(loop.FramesThatMoved() - movedBefore > kMeasuredFrames / 4);
    CHECK(loop.ShowedEveryClip());
    CHECK(loop.MostPipelines() == 2);
}

// The frames of MuClient in the authoring mode, with the tools of the viewer (CA-14 of slice 5), and, since
// slice 6, with the data of the characters and a figure that a panel of the tools opens (CA-12 of slice 6).
namespace {

namespace core = nexum::core;
using mu::characters::CharactersData;
using mu::viewer::ControlsPanel;
using mu::viewer::FormPlace;
using mu::viewer::ViewerTools;
using platform::EventKind;
using Control = ControlsPanel::Control;

// The size of the window of the scene of proof of slice 5. In the default arrangement of the tools, Models,
// Characters, Monsters and Animations are in tabs on the left, the Inspector is on the right and Controls at
// the bottom, and the middle of the scene stays free: the pointer there reaches the viewer
// (ViewerToolsTest.cpp).
constexpr platform::PixelSize kWindow{.width = 1024, .height = 768};
constexpr nexum::render::TargetSize kWindowTarget{.width = kWindow.width, .height = kWindow.height};
constexpr core::Vec2 kOverScene{512.0F, 260.0F};

// The panels of the tools, by the end of the names of their windows: the shell names the window of a panel
// with its text and, after ###, its fixed name (ToolShell.hpp). The tools have the panels Characters and
// Monsters only when they are made with the data of the characters.
constexpr std::size_t kPanelCount = 6;
constexpr std::array<const char*, kPanelCount> kPanelWindows{"###Inspector", "###Models",     "###Characters",
                                                             "###Monsters",  "###Animations", "###Controls"};
constexpr std::size_t kInspectorPanel = 0;
constexpr std::size_t kModelsPanel = 1;
constexpr std::size_t kCharactersPanel = 2;
constexpr std::size_t kMonstersPanel = 3;
constexpr std::size_t kAnimationsPanel = 4;
constexpr std::size_t kControlsPanel = 5;
// The four panels of the tools without the data of the characters, as in slice 5.
constexpr std::array<std::size_t, 4> kPanelsWithoutData{kInspectorPanel, kModelsPanel, kAnimationsPanel,
                                                        kControlsPanel};

// The frames between two acts of the person. ImGui takes the events at the start of its next frame, and a
// change of the pointer and one of a button in frames of their own (the notes of T12 of slice 5).
constexpr int kActPeriod = 10;

enum class ActKind : std::uint8_t {
    // An event of the window, which the tools take first.
    Event,
    // The tab of a panel chosen, as a click on the tab chooses it: ImGui focuses the window of the panel
    // (ImGui::SetWindowFocus), and its next frame draws the panel in place of the others of its tabs. The
    // panels give no place for their tabs.
    ShowTab,
    // The model, a character, a monster, a clip or a state chosen, with the command that a click on its line
    // calls (ModelsPanel::Choose, CharactersPanel::Choose, MonstersPanel::Choose, AnimationsPanel::Choose and
    // AnimationsPanel::ChooseState). The model, the character and the monster chosen in a round are those
    // that the viewer shows, so they are chosen for the Inspector without being opened again.
    ChooseModel,
    ChooseCharacter,
    ChooseMonster,
    ChooseClip,
    ChooseState,
};

struct Act {
    ActKind kind = ActKind::Event;
    platform::Event event;
    // For an event of a click on the panel Controls: the control, at whose middle in the last frame that drew
    // the panel the event happens, because the state that a figure plays moves the controls (its sources and
    // its bonus are lines of the panel).
    std::optional<Control> control;
    // For ShowTab: the window of the panel, by the end of its name.
    const char* window = nullptr;
    // For ChooseCharacter: the form.
    FormPlace form;
    // For ChooseModel, ChooseMonster, ChooseClip and ChooseState: the place of the model in the list, the
    // monster in the data, the clip or the state, counted from 0.
    std::size_t number = 0;
};

[[nodiscard]] Act EventAct(const platform::Event& event) {
    Act act;
    act.event = event;
    return act;
}

[[nodiscard]] Act TabAct(const char* window) {
    Act act;
    act.kind = ActKind::ShowTab;
    act.window = window;
    return act;
}

// The choice of `kind` of the thing at `number`: a model, a monster, a clip or a state.
[[nodiscard]] Act ChoiceAct(ActKind kind, std::size_t number) {
    Act act;
    act.kind = kind;
    act.number = number;
    return act;
}

[[nodiscard]] Act CharacterAct(FormPlace form) {
    Act act;
    act.kind = ActKind::ChooseCharacter;
    act.form = form;
    return act;
}

// What the person of the frames of the viewer does (PersonEvents), with the tools over the scene: each event
// of the pointer, of a button and of the wheel at its place over the scene, which the shell gives ImGui with
// it, and each key let go after it. In a figure, the arrows choose its next state.
void AddPersonOverScene(std::vector<Act>& acts) {
    core::Vec2 place = kOverScene;
    acts.push_back(EventAct(viewer_shell::PointerAt(place)));
    for (platform::Event event : PersonEvents()) {
        if (event.kind == EventKind::PointerMoved) {
            place += event.motion;
        }
        if (event.kind != EventKind::KeyPressed) {
            event.pointer = place;
        }
        acts.push_back(EventAct(event));
        if (event.kind == EventKind::KeyPressed) {
            platform::Event up = event;
            up.kind = EventKind::KeyReleased;
            acts.push_back(EventAct(up));
        }
    }
}

// A click of the left button on `control` of the panel Controls: the pointer there, the button down and the
// button up, each at the middle of the control in the frame before it.
void AddControlClick(std::vector<Act>& acts, Control control) {
    for (const platform::Event& event :
         {viewer_shell::PointerAt(kOverScene),
          viewer_shell::ButtonAt(EventKind::MouseButtonPressed, kOverScene),
          viewer_shell::ButtonAt(EventKind::MouseButtonReleased, kOverScene)}) {
        Act act = EventAct(event);
        act.control = control;
        acts.push_back(act);
    }
}

// What the person does with the panels: the pointer on the line of the texture of the model in the Inspector,
// which shows its small image, and away from it; the light switched off and on, and the end of the clip
// switched to the stop and back, with clicks on the panel Controls; the tab Animations, where the second clip
// is chosen, which the Inspector shows, and then the first; and the tab Models, where the model is chosen,
// which the Inspector shows again.
void AddPanels(std::vector<Act>& acts, core::Vec2 textureLine) {
    acts.push_back(EventAct(viewer_shell::PointerAt(textureLine)));
    acts.push_back(EventAct(viewer_shell::PointerAt(kOverScene)));
    for (const Control control : {Control::Light, Control::Light, Control::StopAtEnd, Control::Repeat}) {
        AddControlClick(acts, control);
    }
    acts.push_back(TabAct(kPanelWindows[kAnimationsPanel]));
    acts.push_back(ChoiceAct(ActKind::ChooseClip, 1));
    acts.push_back(ChoiceAct(ActKind::ChooseClip, 0));
    acts.push_back(TabAct(kPanelWindows[kModelsPanel]));
    acts.push_back(ChoiceAct(ActKind::ChooseModel, 0));
}

// A figure of the data of the tests (TestCharactersData), as the frames with the tools open it.
struct FigureOfFrames {
    // The panel that opens the figure, and the other panel of the figures, in the order of kPanelWindows.
    std::size_t panel = kCharactersPanel;
    std::size_t otherPanel = kMonstersPanel;
    // The choice of its line in that panel, which opens it and chooses it for the Inspector.
    Act choice;
    // The meshes that each frame draws.
    std::size_t drawnMeshes = 0;
    // Its death among its states, which stops at the end of its action.
    std::size_t death = 0;
};

// What the person does with the panels and a figure: the pointer on the line of the first texture of the
// figure in the Inspector, which shows its small image, and away from it; the light switched off and on, the
// end switched to the stop and back, by hand, and the speed and the end back to those of the game, with
// clicks on the panel Controls; the tab Animations, where the death is chosen, which the Inspector shows, and
// then the idle, the first state, which the figure started with; the tabs Models and of the other panel of
// the figures, only seen; and the tab of the panel of the figure, where it is chosen again, which the
// Inspector shows again.
void AddFigurePanels(std::vector<Act>& acts, core::Vec2 textureLine, const FigureOfFrames& figure) {
    acts.push_back(EventAct(viewer_shell::PointerAt(textureLine)));
    acts.push_back(EventAct(viewer_shell::PointerAt(kOverScene)));
    for (const Control control :
         {Control::Light, Control::Light, Control::StopAtEnd, Control::Repeat, Control::BackToGame}) {
        AddControlClick(acts, control);
    }
    acts.push_back(TabAct(kPanelWindows[kAnimationsPanel]));
    acts.push_back(ChoiceAct(ActKind::ChooseState, figure.death));
    acts.push_back(ChoiceAct(ActKind::ChooseState, 0));
    acts.push_back(TabAct(kPanelWindows[kModelsPanel]));
    acts.push_back(TabAct(kPanelWindows.at(figure.otherPanel)));
    acts.push_back(TabAct(kPanelWindows.at(figure.panel)));
    acts.push_back(figure.choice);
}

// The cache of the frames with the tools: the model of the frames as test/model, its texture, and the index
// that lists them, so that the panel Models lists test/model.
[[nodiscard]] std::vector<viewer_test_cache::CacheFile> ToolsCacheFiles() {
    using nexum::assets::CacheResultKind;
    viewer_setup::Bytes model = viewer_setup::BytesOf(FrameModel());
    viewer_setup::Bytes skin = viewer_setup::SkinBytes();
    nexum::assets::CacheIndex index;
    index.conversionVersion = 1;
    index.entries = {viewer_test_cache::ConvertedEntry("sources/test/model", CacheResultKind::Model,
                                                       viewer_setup::kModelPath, model.size()),
                     viewer_test_cache::ConvertedEntry("sources/test/skin", CacheResultKind::Texture,
                                                       viewer_setup::kSkinPath, skin.size())};
    auto indexBytes = nexum::assets::WriteCacheIndex(index);
    REQUIRE_MESSAGE(indexBytes.has_value(), (indexBytes ? "" : indexBytes.error().message));
    std::vector<viewer_test_cache::CacheFile> files;
    files.push_back(viewer_test_cache::CacheFile{.name = std::string(viewer_setup::kModelPath),
                                                 .bytes = std::move(model)});
    files.push_back(
        viewer_test_cache::CacheFile{.name = std::string(viewer_setup::kSkinPath), .bytes = std::move(skin)});
    files.push_back(viewer_test_cache::CacheFile{.name = std::string(nexum::assets::kCacheIndexName),
                                                 .bytes = std::move(*indexBytes)});
    return files;
}

// The cache of the frames with a figure: the cache of the tests of the viewer, with the character and the
// monsters of the tests (ViewerTestCache.hpp), whose index lists test/broken and test/model in the panel
// Models.
[[nodiscard]] std::vector<viewer_test_cache::CacheFile> FigureCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

// The first texture sent for a figure, in the order of the textures of its models, which the Inspector lists
// in that order (ModelInspector::TextureMiddle).
[[nodiscard]] nexum::render::TextureHandle FirstTexture(std::span<const nexum::assets::LoadedModel> figure) {
    for (const nexum::assets::LoadedModel& model : figure) {
        if (!model.textures.empty()) {
            return model.textures.front();
        }
    }
    FAIL("the figure has no texture");
    return {};
}

// The frames of MuClient with the tools, each one complete, in the order of its frame: the act of the person,
// the frame of the tools, the frame of the viewer, and the drawing of the scene with what the tools draw over
// it, without a window, which MuClient presents to its window instead. Each frame with the model or the
// figure shown draws `drawnMeshes` meshes.
class ToolsFrames {
public:
    ToolsFrames(Setup& setup, ViewerTools& tools, nexum::render::OffscreenTarget& target,
                std::size_t drawnMeshes)
        : m_setup(&setup), m_tools(&tools), m_target(&target), m_drawnMeshes(drawnMeshes) {}

    // Frames until the model is shown and the list of the models is there, without acts.
    void WaitForTheModelAndTheList() {
        const nexum::time::MonotonicClock clock;
        while (
            (m_setup->viewer->Loading() || m_tools->List().State() == mu::viewer::ModelListState::Reading) &&
            clock.Elapsed() < viewer_setup::kPatience) {
            // Before the model is shown, the scene has none of its meshes, which a frame counts as failed.
            static_cast<void>(Run(1));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(m_setup->viewer->ModelShown());
        REQUIRE(m_tools->List().State() == mu::viewer::ModelListState::Listed);
    }

    // From the next frame, the frames repeat `acts`, one every kActPeriod frames. `image` is the texture
    // whose small image the Inspector shows, and `modelKind` the kind of a model in the shell.
    void TakeActs(std::vector<Act> acts, nexum::render::TextureHandle image,
                  nexum::authoring::SelectionKind modelKind) {
        m_acts = std::move(acts);
        m_nextAct = 0;
        m_image = image;
        m_modelKind = modelKind;
    }

    // The frames of one round of the acts.
    [[nodiscard]] int RoundFrames() const noexcept { return static_cast<int>(m_acts.size()) * kActPeriod; }

    // Does `act` now, and returns whether it went as the person expects: an event that does not close the
    // viewer, at a control that the panel Controls drew, or a choice in a panel that the tools have.
    [[nodiscard]] bool Do(const Act& act) {
        switch (act.kind) {
        case ActKind::Event:
            return DoEvent(act);
        case ActKind::ShowTab:
            ImGui::SetWindowFocus(act.window);
            return true;
        case ActKind::ChooseModel:
            m_tools->Models().Choose(act.number);
            return true;
        case ActKind::ChooseCharacter:
            if (m_tools->Characters() == nullptr) {
                return false;
            }
            m_tools->Characters()->Choose(act.form);
            return true;
        case ActKind::ChooseMonster:
            if (m_tools->Monsters() == nullptr) {
                return false;
            }
            m_tools->Monsters()->Choose(act.number);
            return true;
        case ActKind::ChooseClip:
            m_tools->Animations().Choose(act.number);
            return true;
        case ActKind::ChooseState:
            m_tools->Animations().ChooseState(act.number);
            return true;
        }
        return false;
    }

    // Runs `count` frames and returns how many failed: a plain number, so that keeping it asks for no memory.
    [[nodiscard]] std::uint32_t Run(int count) {
        ModelViewer& viewer = *m_setup->viewer;
        std::uint32_t failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            if (!m_acts.empty() && m_frames % kActPeriod == 0) {
                if (!Do(m_acts[m_nextAct])) {
                    ++failed;
                }
                m_nextAct = (m_nextAct + 1) % m_acts.size();
            }
            const Seconds frameTime{kFrameTimes[m_nextTime]};
            m_nextTime = (m_nextTime + 1) % kFrameTimes.size();
            m_now += frameTime;
            const float frameBefore = viewer.Cursor().frame;
            const bool framed =
                m_tools->Frame(kWindow, frameTime).has_value() &&
                viewer.Frame(m_now, frameTime, kWindowTarget).has_value() &&
                m_target->DrawScene(viewer.Scene(), m_setup->meshes, m_setup->textures, m_tools->Overlay())
                    .has_value();
            if (!framed || viewer.Scene().Draws().size() != m_drawnMeshes ||
                m_tools->Overlay().Commands().empty()) {
                ++failed;
            }
            if (viewer.Cursor().frame != frameBefore) {
                ++m_framesThatMoved;
            }
            CountWhatPlayed();
            m_mostPipelines = std::max(m_mostPipelines, m_target->LastFrameStats().Total().pipelineChanges);
            CountWhatWasDrawn();
            ++m_frames;
        }
        return failed;
    }

    // Forgets what the frames showed so far, so that the counts below are those of the frames after.
    void ForgetCounts() noexcept {
        m_framesThatMoved = 0;
        m_clipsShown = {};
        m_statesPlayed = {};
        m_framesByHand = 0;
        m_mostPipelines = 0;
        m_framesWithPanel = {};
        m_framesWithImage = 0;
        m_framesInspectingClip = 0;
    }

    // The frames whose drawing showed the clip at another frame than the frame before.
    [[nodiscard]] std::uint64_t FramesThatMoved() const noexcept { return m_framesThatMoved; }
    // Whether each of the first `count` clips of the model was shown.
    [[nodiscard]] bool ShowedClips(std::size_t count) const {
        return std::ranges::all_of(std::span(m_clipsShown).first(count), [](bool shown) { return shown; });
    }
    // How many states of the figure played, and whether the state at `state` played.
    [[nodiscard]] std::size_t StatesPlayed() const {
        return static_cast<std::size_t>(std::ranges::count(m_statesPlayed, true));
    }
    [[nodiscard]] bool PlayedState(std::size_t state) const { return m_statesPlayed.at(state); }
    // The frames in which a state played with the speed or the end chosen by hand.
    [[nodiscard]] std::uint64_t FramesByHand() const noexcept { return m_framesByHand; }
    // The most pipelines a frame bound.
    [[nodiscard]] std::uint32_t MostPipelines() const noexcept { return m_mostPipelines; }
    // The frames in which ImGui drew the window of the panel `panel`, in the order of kPanelWindows.
    [[nodiscard]] std::uint64_t FramesWithPanel(std::size_t panel) const {
        return m_framesWithPanel.at(panel);
    }
    // The frames in which the tools drew the small image of the texture of TakeActs.
    [[nodiscard]] std::uint64_t FramesWithImage() const noexcept { return m_framesWithImage; }
    // The frames in which the Inspector had a clip chosen, and not the model or the figure.
    [[nodiscard]] std::uint64_t FramesInspectingClip() const noexcept { return m_framesInspectingClip; }

private:
    [[nodiscard]] bool DoEvent(const Act& act) {
        platform::Event event = act.event;
        if (act.control) {
            const std::optional<core::Vec2> middle = m_tools->Controls().Middle(*act.control);
            if (!middle) {
                return false;
            }
            event.pointer = *middle;
        }
        return m_tools->OnEvent(event) == mu::viewer::ViewerAnswer::Continue;
    }

    // What the viewer played in the last frame: its clip, its state, and whether the state had its speed or
    // its end by hand.
    void CountWhatPlayed() {
        const ModelViewer& viewer = *m_setup->viewer;
        m_clipsShown.at(viewer.Clip() % m_clipsShown.size()) = true;
        if (const std::optional<std::size_t> state = viewer.State()) {
            m_statesPlayed.at(*state % m_statesPlayed.size()) = true;
            if (viewer.SpeedByHand() || viewer.EndByHand()) {
                ++m_framesByHand;
            }
        }
    }

    // What the last frame of the tools drew: the window of each panel, from the drawing that ImGui made,
    // where each window has its list (ImDrawList::_OwnerName, its name); the small image of the texture of
    // TakeActs; and whether the Inspector had a clip chosen.
    void CountWhatWasDrawn() {
        std::array<bool, kPanelCount> drawn{};
        if (const ImDrawData* const drawData = ImGui::GetDrawData(); drawData != nullptr) {
            for (const ImDrawList* const drawList : drawData->CmdLists) {
                const std::string_view owner = drawList->_OwnerName != nullptr ? drawList->_OwnerName : "";
                for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
                    drawn.at(panel) = drawn.at(panel) || owner.ends_with(kPanelWindows.at(panel));
                }
            }
        }
        for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
            if (drawn.at(panel)) {
                ++m_framesWithPanel.at(panel);
            }
        }
        if (std::ranges::any_of(m_tools->Overlay().Commands(),
                                [this](const nexum::render::OverlayCommand& command) {
                                    return command.texture == m_image;
                                })) {
            ++m_framesWithImage;
        }
        const std::optional<nexum::authoring::Selected> chosen = m_tools->Shell().Choice().Current();
        if (chosen && m_modelKind && chosen->kind != *m_modelKind) {
            ++m_framesInspectingClip;
        }
    }

    Setup* m_setup;
    ViewerTools* m_tools;
    nexum::render::OffscreenTarget* m_target;
    std::size_t m_drawnMeshes;
    std::vector<Act> m_acts;
    std::size_t m_nextAct = 0;
    nexum::render::TextureHandle m_image;
    std::optional<nexum::authoring::SelectionKind> m_modelKind;
    Seconds m_now{0.0};
    std::size_t m_nextTime = 0;
    std::uint64_t m_frames = 0;
    std::uint64_t m_framesThatMoved = 0;
    // The clips of the model, or the actions of the figure, that were shown, and the states that played.
    std::array<bool, 8> m_clipsShown{};
    std::array<bool, mu::characters::kMostFigureStates> m_statesPlayed{};
    std::uint64_t m_framesByHand = 0;
    std::uint32_t m_mostPipelines = 0;
    std::array<std::uint64_t, kPanelCount> m_framesWithPanel{};
    std::uint64_t m_framesWithImage = 0;
    std::uint64_t m_framesInspectingClip = 0;
};

// What the measured frames did: how many failed, the requests for memory that they made, with where the
// first came from on Linux and macOS, the ticks that they ran and the messages that they wrote to the log.
struct Measured {
    std::uint32_t failed = 0;
    AllocationTally tally;
    std::string origins;
    std::uint64_t ticks = 0;
    std::uint64_t messages = 0;
};

// The warm-up of the frames with the tools is longer than the one of the viewer alone. First a round of the
// acts of the person, in which ImGui makes each window and list that the acts need. Then, after the GPU has
// run everything, a second round, which brings the lists of SDL to their final size (GpuDevice::WaitForIdle):
// from its third frame on, its frames take turns with the two command buffers that the measured frames take,
// so each of them does every kind of frame of a round. Three frames are not enough here, because not every
// frame of a round binds the same textures: a command buffer keeps the textures it bound in a list that grows
// the first time it binds more of them, and the frames in which the Inspector shows the small image of a
// texture that the scene does not draw, as the head that the data of the monster hide, bind one more (seen
// on Direct3D 12 and Metal, not on Vulkan). The kMeasuredFrames frames measured after it go through the acts
// again, about twice.
[[nodiscard]] Measured MeasureFrames(Setup& setup, ToolsFrames& loop) {
    REQUIRE(loop.Run(loop.RoundFrames()) == 0);
    REQUIRE(setup.device.WaitForIdle().has_value());
    REQUIRE(loop.Run(loop.RoundFrames()) == 0);
    loop.ForgetCounts();

    const std::uint64_t ticksBefore = setup.viewer->Ticks().ElapsedTicks();
    const std::uint64_t messagesBefore = setup.sink.Messages();
    Measured measured;
    {
        const AllocationCounter counter;
        measured.failed = loop.Run(kMeasuredFrames);
        measured.tally = counter.Tally();
    }
    // On Linux and macOS, a failure also says where the first requests came from.
    measured.origins = frame_allocations::DescribeCountedRequests();
    measured.ticks = setup.viewer->Ticks().ElapsedTicks() - ticksBefore;
    measured.messages = setup.sink.Messages() - messagesBefore;
    return measured;
}

// What the frames of a figure measured by MeasureFrames must show: no frame failed and none asked for memory,
// and the frames went through every part of the frame of the viewer with a figure and of the tools with the
// data of the characters.
void CheckFigureFrames(const Measured& measured, const ToolsFrames& loop, ViewerTools& tools,
                       const FigureOfFrames& figure) {
    CHECK(measured.failed == 0);
    CHECK_MESSAGE(measured.tally.requests == 0, measured.tally.requests, " requests for memory (",
                  measured.tally.bytes, " bytes) in ", kMeasuredFrames, " frames\n", measured.origins);
    // Of the viewer: more than a thousand ticks, the reports of the ticks in the log, the figure moving in
    // many frames, the states of a round (the first four, which the arrows choose from the idle, and the
    // death, which the panel Animations chooses), a state with the speed and the end of the game and by hand,
    // and the pipelines of the meshes of the figure, opaque and glowing, with the one of the tools, in a
    // frame.
    CHECK(measured.ticks > 1000);
    CHECK(measured.messages >= 10);
    CHECK(loop.FramesThatMoved() > kMeasuredFrames / 4);
    CHECK(loop.StatesPlayed() == 5);
    for (const std::size_t state :
         {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{3}, figure.death}) {
        CAPTURE(state);
        CHECK(loop.PlayedState(state));
    }
    CHECK(loop.FramesByHand() > 0);
    CHECK(loop.FramesByHand() < kMeasuredFrames);
    CHECK(loop.MostPipelines() == 3);
    // Of the tools: the six panels open, the Inspector and Controls drawn in each frame, Models, Characters,
    // Monsters and Animations, in tabs, each in some of them, the Inspector with the figure and with a state,
    // and the small image of a texture of the figure.
    for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
        const std::string_view window = kPanelWindows.at(panel);
        CAPTURE(window);
        CHECK(tools.Shell().IsPanelOpen(window.substr(3)));
        CHECK(loop.FramesWithPanel(panel) > 0);
    }
    CHECK(loop.FramesWithPanel(kInspectorPanel) == kMeasuredFrames);
    CHECK(loop.FramesWithPanel(kControlsPanel) == kMeasuredFrames);
    CHECK(loop.FramesWithPanel(kModelsPanel) + loop.FramesWithPanel(kCharactersPanel) +
              loop.FramesWithPanel(kMonstersPanel) + loop.FramesWithPanel(kAnimationsPanel) ==
          kMeasuredFrames);
    CHECK(loop.FramesInspectingClip() > 0);
    CHECK(loop.FramesInspectingClip() < kMeasuredFrames);
    CHECK(loop.FramesWithImage() > 0);
}

// The frames with the tools made with the data of the characters of the tests (TestCharactersData), where the
// person opens `figure` in its panel, which chooses it for the Inspector, and then repeats what it does over
// the scene and with the panels (AddFigurePanels).
void MeasureFigure(const FigureOfFrames& figure) {
    REQUIRE(frame_allocations::CountsSdlRequests());
    auto setup =
        viewer_setup::MakeSetupOf<CountingLogSink>(FigureCacheFiles(), std::chrono::milliseconds{0}, {});
    auto target = nexum::render::OffscreenTarget::Create(setup->device, kWindowTarget);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    // The data of the panels outlive the tools, which go before the setup.
    const core::Result<CharactersData> data = viewer_test_cache::TestCharactersData();
    auto tools = std::make_unique<ViewerTools>(*setup->viewer, *setup->workers, &setup->vfs, &data,
                                               setup->textures, setup->log);
    REQUIRE(tools->Characters() != nullptr);
    REQUIRE(tools->Monsters() != nullptr);
    ToolsFrames loop(*setup, *tools, *target, figure.drawnMeshes);
    REQUIRE(loop.Do(figure.choice));
    loop.WaitForTheModelAndTheList();
    REQUIRE(loop.Run(viewer_shell::kSettledFrames) == 0);
    const std::optional<nexum::authoring::Selected> chosen = tools->Shell().Choice().Current();
    REQUIRE(chosen.has_value());
    const std::optional<core::Vec2> textureLine = tools->InspectorOfModel().TextureMiddle(0);
    REQUIRE(textureLine.has_value());
    std::vector<Act> acts;
    AddPersonOverScene(acts);
    AddFigurePanels(acts, *textureLine, figure);
    loop.TakeActs(std::move(acts), FirstTexture(setup->viewer->FigureModels()), chosen->kind);
    const Measured measured = MeasureFrames(*setup, loop);
    CheckFigureFrames(measured, loop, *tools, figure);
}

} // namespace

TEST_CASE("[0005-CA-14] after two rounds of the person as warm-up, 1000 frames of the viewer with the "
          "tools, their four panels open and a model playing, ask for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    auto setup =
        viewer_setup::MakeSetupOf<CountingLogSink>(ToolsCacheFiles(), std::chrono::milliseconds{0}, {});
    auto target = nexum::render::OffscreenTarget::Create(setup->device, kWindowTarget);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    // The tools point to the viewer and give their textures back to its store, so they go before the setup.
    // Without the data of the characters, they have the four panels of slice 5.
    auto tools = std::make_unique<ViewerTools>(*setup->viewer, *setup->workers, &setup->vfs, nullptr,
                                               setup->textures, setup->log);
    const auto opened = setup->viewer->Open(viewer_setup::kModelName);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
    ToolsFrames loop(*setup, *tools, *target, kDrawnMeshes);
    loop.WaitForTheModelAndTheList();

    // The person chooses the model in the panel Models, and the Inspector shows it.
    tools->Models().Choose(0);
    REQUIRE(loop.Run(viewer_shell::kSettledFrames) == 0);
    const std::optional<nexum::authoring::Selected> chosen = tools->Shell().Choice().Current();
    REQUIRE(chosen.has_value());
    const nexum::assets::LoadedModel* const shown = setup->viewer->Shown();
    REQUIRE(shown != nullptr);
    REQUIRE_FALSE(shown->textures.empty());
    const std::optional<core::Vec2> textureLine = tools->InspectorOfModel().TextureMiddle(0);
    REQUIRE(textureLine.has_value());
    std::vector<Act> acts;
    AddPersonOverScene(acts);
    AddPanels(acts, *textureLine);
    loop.TakeActs(std::move(acts), shown->textures.front(), chosen->kind);
    const Measured measured = MeasureFrames(*setup, loop);

    CHECK(measured.failed == 0);
    CHECK_MESSAGE(measured.tally.requests == 0, measured.tally.requests, " requests for memory (",
                  measured.tally.bytes, " bytes) in ", kMeasuredFrames, " frames\n", measured.origins);
    // The measured frames went through every part of the frame of the viewer, as those of the viewer alone:
    // more than a thousand ticks, the reports of the ticks in the log, the clip moving in many frames, each
    // clip of the model, and the pipelines of its meshes, opaque and glowing, with the one of the tools, in a
    // frame.
    CHECK(measured.ticks > 1000);
    CHECK(measured.messages >= 10);
    CHECK(loop.FramesThatMoved() > kMeasuredFrames / 4);
    CHECK(loop.ShowedClips(3));
    CHECK(loop.MostPipelines() == 3);
    // And through every part of the tools: the four panels open, the Inspector and Controls drawn in each
    // frame, Models and Animations, in tabs, each in some of them, the Inspector with the model and with a
    // clip, and the small image of the texture. The tools without the data have no panels Characters and
    // Monsters.
    for (const std::size_t panel : kPanelsWithoutData) {
        const std::string_view window = kPanelWindows.at(panel);
        CAPTURE(window);
        CHECK(tools->Shell().IsPanelOpen(window.substr(3)));
        CHECK(loop.FramesWithPanel(panel) > 0);
    }
    CHECK(loop.FramesWithPanel(kCharactersPanel) == 0);
    CHECK(loop.FramesWithPanel(kMonstersPanel) == 0);
    CHECK(loop.FramesWithPanel(kInspectorPanel) == kMeasuredFrames);
    CHECK(loop.FramesWithPanel(kControlsPanel) == kMeasuredFrames);
    CHECK(loop.FramesWithPanel(kModelsPanel) + loop.FramesWithPanel(kAnimationsPanel) == kMeasuredFrames);
    CHECK(loop.FramesInspectingClip() > 0);
    CHECK(loop.FramesInspectingClip() < kMeasuredFrames);
    CHECK(loop.FramesWithImage() > 0);
}

// CA-12 of slice 6. The character of the class of the tests whose glow of the hair pulses, so each frame
// lights it again: the skeleton and the 5 parts, whose 6 meshes are drawn, the hair glowing
// (ViewerTestCache.hpp).
TEST_CASE(
    "[0006-CA-12] after two rounds of the person as warm-up, 1000 frames of the viewer with "
    "the tools, their six panels open and a character of 5 parts playing its states, ask for no memory") {
    MeasureFigure(FigureOfFrames{
        .panel = kCharactersPanel,
        .otherPanel = kMonstersPanel,
        .choice = CharacterAct(FormPlace{.characterClass = 1, .form = 0}),
        .drawnMeshes = 6,
        .death = static_cast<std::size_t>(mu::characters::ClassState::Death),
    });
}

// The beast of the tests, whose data hide its head and make its patch glow, so 2 of its 3 meshes are drawn,
// one of them glowing.
TEST_CASE("[0006-CA-12] after two rounds of the person as warm-up, 1000 frames of the viewer with "
          "the tools, their six panels open and a monster with a glowing mesh playing its states, ask for no "
          "memory") {
    MeasureFigure(FigureOfFrames{
        .panel = kMonstersPanel,
        .otherPanel = kCharactersPanel,
        .choice = ChoiceAct(ActKind::ChooseMonster, viewer_test_cache::kBeast),
        .drawnMeshes = 2,
        .death = static_cast<std::size_t>(mu::characters::MonsterState::Death),
    });
}
