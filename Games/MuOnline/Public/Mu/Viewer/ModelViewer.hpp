#pragma once

// The screen of the model viewer, only in the development build (the plan of slice 4, "O visualizador"): a
// model of the cache, loaded by a worker while the screen shows only its background, then drawn with its
// textures and playing its clips. It starts without a model, and opens one model at a time, in place of the
// one before (the plan of slice 5, "Trocar de modelo"); what it opens, and the queue of the loads, is kept by
// FigureOpening, and the viewer draws the figure once it is open (the plan of slice 6, "A abertura de figuras
// (P-0048)"). Since slice 6, it also opens a character: the model of the player gives the skeleton, the clips
// and the pose, and the meshes of the 5 parts of a form are drawn with it (Mu/Viewer/CharacterFigure.hpp, the
// plan of slice 6, "A peça sobre o esqueleto"); and a monster, its monster model with the meshes and the
// light of its data, or the parts of its body over the pose of the model of the player
// (Mu/Viewer/MonsterFigure.hpp, the plan of slice 6, "O desenho com os dados"). A character and a monster
// play their states (Mu/Characters/FigureStates.hpp, the plan of slice 6, "As regras dos personagens e dos
// monstros"): each state plays its action at the speed and with the end of the game, from the data, which
// can still be changed by hand; the figure starts in its first state, the idle, and a state is chosen by hand
// too, without the cycle of actions that the server commands (TD-0069). A loose model has no data, so its
// clips play at the speed and with the end chosen by hand. What the viewer does is in its commands, in one
// place (the plan of slice 5, "O visualizador com os painéis"): the keyboard calls them, and the panels of
// the authoring shell call the same ones. The mouse moves the camera in the scene:
//
//   left button and drag   turns the camera around the model
//   wheel                  nearer and farther
//   → and ←                next and previous clip (ChooseClip), or, in a figure with states, next and
//   previous
//                          state that the model can play (ChooseState); the new one starts at key 0, without
//                          blending
//   Space                  pause and go on (SetPaused)
//   .                      while paused, one tick (StepOneTick)
//   + and -                the speed 0.05 key per tick higher or lower, from 0 to 5 (SpeedUp and SlowDown)
//   E                      the end of the clip: Repeat or Stop at the end (SetEnd)
//   L                      the factor of the direction of the light on and off (SetLightOn)
//   Home                   the camera back to where it started (ResetCamera)
//   Esc                    closes the viewer
//
// The rules of MU come from Mu/Assets (the state and the light of each mesh), from Mu/Characters (the states
// of a figure) and from the knowledge center (the clips of 0 or 1 key, its spec of the animations, section
// 7.1). The rest is the viewer's own and provisional: the state chosen by hand (TD-0069), the change of clip
// without blending (TD-0054) and the keys fixed in the code (TD-0053). The title of the window is fixed: what
// the viewer shows is in the getters, for the panels.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/FigureStates.hpp"
#include "Mu/Foundation/TickReportText.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ViewerCamera.hpp"
#include "Nexum/Animation/BonePalette.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"
#include "Nexum/Time/WallTimer.hpp"

namespace mu::viewer {

// The color behind the model, and the whole screen while it loads.
inline constexpr nexum::core::Rgba8 kBackground{.r = 40, .g = 44, .b = 52, .a = 255};

// The speed chosen by hand, in keys per tick: it starts at 0.25 and moves by steps of 0.05, from 0 to 5. A
// loose model plays at it; a state of a character or of a monster plays at the speed of the game, from its
// data (ADR 0037), until it is changed by hand.
inline constexpr std::uint32_t kStartSpeedSteps = 5;
inline constexpr std::uint32_t kMostSpeedSteps = 100;
inline constexpr float kSpeedStep = 0.05F;

// A state of the figure shown, as Mu/Characters/FigureStates.hpp gives it, with its texts kept by the viewer,
// so the data need not outlive the call that opened the figure.
struct StateOfFigure {
    // In Portuguese, as the panel Animations shows it: "Parado", "Andar".
    std::string name;
    // The clip of the model whose skeleton gives the pose that the state plays.
    std::uint16_t action = 0;
    // The speed and the end of the game.
    characters::ActionTiming timing;
    // How the game adds a bonus to the speed, which the viewer does not (TD-0063).
    characters::SpeedBonus bonus = characters::SpeedBonus::None;
    // Where the action and its end come from, and where the speed comes from.
    std::string actionSource;
    std::string speedSource;
};

// What the viewer answers after an event.
enum class ViewerAnswer : std::uint8_t { Continue, Close };

class ModelViewer {
public:
    // The wall time between two reports of the tick loop in the log, with the times of the frames.
    static constexpr nexum::time::Seconds kReportPeriod{5.0};

    // A viewer without a model, which shows only its background until Open asks for one, and writes the mark
    // of the authoring mode to the log. The models it opens look for their textures in `textureFolders`, in
    // their order, as mu::assets::TextureFolderPathOf gives their paths (--textures), or, when it is empty,
    // each in the folder of its own model (mu::assets::TextureFolderOfModel). The job system, the loader and
    // `log` must outlive the viewer; the loader must be Idle, and only the viewer uses it.
    [[nodiscard]] static std::unique_ptr<ModelViewer>
    Start(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader,
          std::vector<std::string> textureFolders, nexum::debug::Logger& log, nexum::time::Seconds now);

    ModelViewer(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader,
                std::vector<std::string> textureFolders, nexum::debug::Logger& log, nexum::time::Seconds now);
    ModelViewer(const ModelViewer&) = delete;
    ModelViewer& operator=(const ModelViewer&) = delete;
    ModelViewer(ModelViewer&&) = delete;
    ModelViewer& operator=(ModelViewer&&) = delete;
    // Gives the meshes and the textures of the model shown back to the loader, through FigureOpening.
    ~ModelViewer();

    // One frame, in the order of III.4 of the reference spec: the loads that ended (every job of the job
    // system that ended is completed, and what was read sent to the GPU within its budget), the ticks, and
    // then the drawing, which only reads. `now` is the monotonic time of the frame, for the reports,
    // `frameTime` the time since the frame before, and `target` the size in pixels of what the frame is drawn
    // into. A model that could not be opened leaves the viewer without a model, as it was before Open asked
    // for it, and Failure says which model and why (the decision of the owner in slice 5, T19). Once the
    // model is shown, a frame never asks for memory (INV-13), but for the report of the ticks every
    // kReportPeriod.
    [[nodiscard]] nexum::core::Result<void> Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime,
                                                  nexum::render::TargetSize target);

    // A key, a button, a move of the pointer or a turn of the wheel; the other events change nothing. A key
    // calls its command; one that the system sends again because it is held only repeats the clip and the
    // speed.
    [[nodiscard]] ViewerAnswer OnEvent(const nexum::platform::Event& event) noexcept;

    // The commands of the viewer, which the keys call (OnEvent) and the panels call too. They change what the
    // next frame draws and may come at any time, before a frame or between two: one for the clip or the
    // camera before the model is shown changes nothing. Only Open asks for memory.

    // Opens the model `name`, by its path in the cache without the folder of the models and without the
    // ending, as --model gives it (monster/monster01), in place of the one shown: the meshes and the textures
    // of that one go back to the loader at once, and the screen shows only its background until the worker
    // has read the new one, and the frames have sent it to the GPU. While another model loads, the new one
    // waits for that load to end (the loader loads one model at a time), and the model that loaded then goes
    // back to the loader without being shown; a model asked while another one waits takes its place. The clip
    // starts again from the first one, and the camera frames the new model; the pause, the speed, the end and
    // the light stay as they were. A model that cannot be opened, because the workers refuse its loading now
    // or because it does not load later, leaves the viewer without a model and goes to Failure and to the
    // log, and a model that waited for it loads after it. Refuses, with the reason, a name that does not make
    // a path of the cache (mu::assets::ModelPathOfName), which changes nothing. The model is a figure of one
    // model, which FigureOpening opens.
    [[nodiscard]] nexum::core::Result<void> Open(std::string_view name);
    // Opens the character of the form `form` of the class `characterClass` of `data`, by their places in the
    // data, in place of the figure shown, as Open does with a model: the model of the player and then the 5
    // parts of the form load one after the other (CharacterFigure), with their textures in the folder of the
    // player that the data give, and not in the folders of the viewer. Once the last is on the GPU, the
    // character is drawn with the skeleton and the clips of the model of the player, whose pose is the bones
    // of the scene, and the meshes of the parts in the order of kPartDrawingOrder, each vertex with the bone
    // of the same index of that pose (the knowledge center, its spec of the animations, section 9). A part
    // that does not fit that skeleton (nexum::animation::CheckPartFits) leaves the viewer without a figure,
    // with the reason in Failure and in the log, as a part that cannot be loaded does. The character is lit
    // as the own player, and in a class whose hair pulses, the glow pulses with the ticks (mu::assets::
    // ViewerCharacterLighting); the light of the object stays as SetLightOn left it. Refuses, with the
    // reason, a class or a form that the data do not have and a name that does not make a path of the cache,
    // which change nothing. The data need not outlive the call.
    [[nodiscard]] nexum::core::Result<void> OpenCharacter(const characters::CharactersData& data,
                                                          std::size_t characterClass, std::size_t form);
    // Opens the monster `monster` of `data`, by its place in the data, in place of the figure shown, as Open
    // does with a model (MonsterFigure). A monster with a monster model loads it with its textures in the
    // folder that the data give, and not in the folders of the viewer; it is drawn as a loose model is, with
    // its own skeleton and clips, but the mesh that its data hide is left out and the one that they make glow
    // is added to the image (mu::assets::StateOfMesh). A monster with the body of a character, as the
    // Skeleton, loads the model of the player and then the parts of its body, one after the other, with their
    // textures in the folder of the body, and is drawn as a character is: each part must fit the skeleton of
    // the model of the player, whose pose is the bones of the scene. Either way, the light of its body is the
    // floor of the viewer plus the light of its look level, and its glow has the strength of its data
    // (mu::assets::ViewerMonsterLighting); the light of the object stays as SetLightOn left it. Refuses, with
    // the reason, a monster that the data do not have and a name that does not make a path of the cache,
    // which change nothing. The data need not outlive the call.
    //
    // OpenCharacter and OpenMonster keep the states of the figure (characters::ClassStates and
    // characters::MonsterStates): once the figure is shown, it plays its first state, the idle, at the speed
    // and with the end of the game, or, when the model has no clip for its action, its first clip, as a loose
    // model does, at the speed and with the end chosen by hand. The log says each state whose action the
    // model does not have.
    [[nodiscard]] nexum::core::Result<void> OpenMonster(const characters::CharactersData& data,
                                                        std::size_t monster);
    // Plays the clip of the model numbered `clip`, counted from 0, from its key 0 and without blending with
    // the one before (TD-0054), as the arrows do with a loose model; a tick asked by StepOneTick is
    // forgotten. In a figure with states, no state plays then, and the clip plays at the speed and with the
    // end chosen by hand. A clip the model does not have changes nothing.
    void ChooseClip(std::size_t clip) noexcept;
    // Plays the state at `state` in States(): its action, from key 0 and without blending with the one
    // before (TD-0054), at the speed and with the end of the game, which take the place of those chosen by
    // hand, as the arrows do in a figure with states; a tick asked by StepOneTick is forgotten. A state that
    // the figure shown does not have, or whose action the model cannot play (CanPlay), changes nothing.
    void ChooseState(std::size_t state) noexcept;
    // The speed and the end of the state that plays back to those of the game, while its clip goes on where
    // it is (the button "Voltar à do jogo"); without a state playing, nothing changes.
    void BackToGame() noexcept;
    // Holds the clip where it is, or lets it go on. Either way, a tick asked by StepOneTick is forgotten.
    void SetPaused(bool paused) noexcept;
    // While paused, the next tick moves the clip, and only that one; without the pause, it does nothing.
    void StepOneTick() noexcept;
    // The speed chosen by hand, in steps of kSpeedStep keys per tick; more than kMostSpeedSteps counts as
    // kMostSpeedSteps. While a state plays, its speed is then the one chosen by hand.
    void SetSpeedSteps(std::uint32_t steps) noexcept;
    // + and -: the first step of kSpeedStep above the speed that plays, or below it, chosen by hand
    // (SetSpeedSteps), from 0 to kMostSpeedSteps steps. A speed of the game between two steps goes to the
    // nearer step on that side: 0.33 goes to 0.35 or to 0.30. At 5 or faster, + changes nothing, and so does
    // - at 0.
    void SpeedUp() noexcept;
    void SlowDown() noexcept;
    // How the clip ends, chosen by hand: Repeat or StopAtEnd. While a state plays, its end is then the one
    // chosen by hand.
    void SetEnd(nexum::animation::ClipEnd end) noexcept;
    // The factor of the direction of the light, on or off; off, the color is flat.
    void SetLightOn(bool on) noexcept;
    // The camera back to where it started.
    void ResetCamera() noexcept;

    // The part of the target, in pixels, where the scene is seen, such as the center that the panels of the
    // tools leave free: the camera frames the model in it, and the drawing still fills the whole target (the
    // decision of the owner in slice 5, T24). Nothing, as the viewer starts, is the whole target. Each frame
    // cuts the area to its target, and an area with nothing inside the target is the whole target too.
    void SetSceneArea(std::optional<nexum::render::ClipRect> area) noexcept { m_sceneArea = area; }
    [[nodiscard]] const std::optional<nexum::render::ClipRect>& SceneArea() const noexcept {
        return m_sceneArea;
    }

    // What the last frame draws, for WindowTarget::PresentScene or OffscreenTarget::DrawScene.
    [[nodiscard]] const nexum::render::SceneList& Scene() const noexcept { return m_scene; }

    // The title of the window, given once when the window opens and the same while the viewer runs (CA-13
    // of slice 5): what the viewer shows is in the getters below, for the panels, and never in the title.
    [[nodiscard]] std::string_view Title() const noexcept;

    // Whether a model, a character or a monster was asked and is not shown yet: one that loads, or one that
    // waits for another to load.
    [[nodiscard]] bool Loading() const noexcept { return m_opening.Loading(); }
    // Whether a model, a character or a monster is shown.
    [[nodiscard]] bool ModelShown() const noexcept { return m_opening.Opened(); }
    // The name of the model the viewer opened last, shown, loading, waiting or that could not be opened, as
    // Open took it, the name of the form of the character that OpenCharacter opened last, or the name of the
    // monster that OpenMonster opened last; empty before the first.
    [[nodiscard]] std::string_view ModelName() const noexcept { return m_opening.Name(); }
    // What the figure that the viewer opened last is, as ModelName names it: a loose model, a character or a
    // monster; a model before the first.
    [[nodiscard]] FigureKind Kind() const noexcept { return m_opening.Kind(); }
    // The last model that could not be opened since the last Open that took a name, and why; nothing when
    // none failed. A model that failed while another waited for it stays here while the other one loads.
    [[nodiscard]] const std::optional<OpenFailure>& Failure() const noexcept { return m_opening.Failure(); }
    [[nodiscard]] const nexum::time::TickClock& Ticks() const noexcept { return m_ticks; }
    // The clips of the model shown, in their order, or those of the model of the player of the character or
    // of the body shown; none without a model.
    [[nodiscard]] std::span<const nexum::assets::ModelClip> Clips() const noexcept;
    // The model shown, as the loader gave it, with its meshes and its textures on the GPU, for the inspector
    // of the model: for a character or a monster with a body, the model of the player, whose skeleton gives
    // the pose; nothing without a model shown.
    [[nodiscard]] const nexum::assets::LoadedModel* Shown() const noexcept {
        return m_opening.Opened() ? &m_opening.Models().front() : nullptr;
    }
    // The models of the figure shown, as the loader gave them, in the order of the figure: the model alone,
    // or the model of the player and then the parts of a character, in the order they are drawn, or of the
    // body of a monster; none without a figure shown.
    [[nodiscard]] std::span<const nexum::assets::LoadedModel> FigureModels() const noexcept {
        return m_opening.Models();
    }
    // The models of the figure shown whose meshes are drawn, in the order of the figure: the model alone, for
    // a loose model or a monster model, or the parts of a character or of a body, after the model of the
    // player, which only gives the pose (Shown); none without a figure shown. MeshStates has their meshes,
    // in this order.
    [[nodiscard]] std::span<const nexum::assets::LoadedModel> DrawnModels() const noexcept;
    // Where the data of the figure shown come from: the source of the class of a character, or of the
    // monster, as the data give it (ADR 0037); empty for a loose model, which has no data, and without a
    // figure shown.
    [[nodiscard]] std::string_view FigureSource() const noexcept;
    // The states of the figure shown, in the order of characters::ClassStates or characters::MonsterStates;
    // none for a loose model, or without a figure shown.
    [[nodiscard]] std::span<const StateOfFigure> States() const noexcept;
    // The place in States() of the state that plays: the one that the figure started with, or that
    // ChooseState chose last, until another clip is chosen; nothing for a loose model.
    [[nodiscard]] std::optional<std::size_t> State() const noexcept { return m_state; }
    // Whether the state at `state` is in States() and the model has a clip for its action.
    [[nodiscard]] bool CanPlay(std::size_t state) const noexcept;
    // While a state plays, whether its speed, or its end, is the one chosen by hand, and not the one of the
    // game; false without a state playing.
    [[nodiscard]] bool SpeedByHand() const noexcept { return m_state.has_value() && m_speedByHand; }
    [[nodiscard]] bool EndByHand() const noexcept { return m_state.has_value() && m_endByHand; }
    // The state of each mesh that the figure shown draws, as the viewer draws it (mu::assets::StateOfMesh):
    // the meshes of the model, in its order, or those of the parts of a character or of a body, in the order
    // the parts are drawn. A mesh LeftOut is not drawn, and neither is a mesh with nothing to draw, whose
    // handle is empty (LoadedModel::meshes), whatever its state; none without a model.
    [[nodiscard]] std::span<const assets::MeshState> MeshStates() const noexcept;
    [[nodiscard]] std::size_t Clip() const noexcept { return m_clip; }
    [[nodiscard]] nexum::animation::ClipCursor Cursor() const noexcept { return m_cursor; }
    // The speed chosen by hand, in steps of kSpeedStep.
    [[nodiscard]] std::uint32_t SpeedSteps() const noexcept { return m_speedSteps; }
    // The speed and the end that the clip plays with: those of the game while a state plays and they were not
    // changed by hand, and those chosen by hand otherwise.
    [[nodiscard]] float Speed() const noexcept;
    [[nodiscard]] nexum::animation::ClipEnd End() const noexcept;
    [[nodiscard]] bool Paused() const noexcept { return m_paused; }
    [[nodiscard]] bool LightOn() const noexcept { return m_lighting.lightOn; }
    // The camera, once the model is shown.
    [[nodiscard]] const ViewerCamera* Camera() const noexcept { return m_camera ? &*m_camera : nullptr; }

private:
    // A mesh that the viewer draws, with its state.
    struct DrawnMesh {
        nexum::render::MeshHandle mesh;
        nexum::render::TextureHandle texture;
        assets::MeshState state = assets::MeshState::Opaque;
    };

    // How a figure is lit (Mu/Assets/MeshDrawing.hpp).
    enum class FigureLight : std::uint8_t {
        // A loose model: m_lighting, as a monster of the look level 0 on the floor of the viewer.
        LooseModel,
        // A character, as the own player, with the glow of the hair pulsing when its class says so.
        OwnPlayer,
        // A monster, with the light of its data.
        Monster,
    };

    // How the viewer draws the figure asked last, from the data that gave it.
    struct FigureLook {
        // Whether the first model only gives the skeleton, the clips and the pose, and the meshes of the
        // others are drawn with it: a character, or a monster with the body of a character. Otherwise, the
        // figure is one model, which draws its own meshes with its own pose.
        bool partsOverPose = false;
        // The meshes that the data leave out of the drawing and make glow: those of a monster model, and none
        // in the other figures.
        assets::MeshesOfData meshes;
        FigureLight light = FigureLight::LooseModel;
        // OwnPlayer: whether the glow of the hair pulses.
        bool hairPulses = false;
        // Monster: the light of the body and the strength of the glow, from its data.
        assets::ModelLighting monsterLighting;
        // The states that the figure plays: none for a loose model.
        std::vector<StateOfFigure> states;
        // Where the data of the figure come from: the source of the class or of the monster, and none for a
        // loose model.
        std::string source;
    };

    // Asks FigureOpening for the figure, and forgets the drawing of the one shown; `look` says how the figure
    // is drawn once it is open.
    [[nodiscard]] nexum::core::Result<void> OpenFigure(FigureRequest figure, FigureLook look);
    // Forgets the drawing of the model shown, whose meshes and textures FigureOpening gave back to the
    // loader, and leaves the screen with only its background, which Show expects.
    void ForgetShown() noexcept;
    // Moves the opening on, and shows the figure once it is open. A figure that cannot be shown goes back to
    // the loader, and fails.
    void MoveOpeningOn();
    // Gets the figure, whose models FigureOpening keeps, ready to be drawn: the meshes of the models drawn,
    // the skeleton of the first model and the room of its pose, and the camera; then writes to the log what
    // was loaded, and plays its first clip. Refuses a part of a character or of a body that does not fit the
    // skeleton, and a figure with more meshes to draw than a scene holds.
    [[nodiscard]] nexum::core::Result<void> Show(std::span<const nexum::assets::LoadedModel> models);
    // Keeps, after those of the models before, the state of each mesh of the model, with the meshes of the
    // data of the figure, and the meshes that the viewer draws, each with its state, and writes to the log
    // what it cannot draw of their materials, naming the model `name`. Gives the numbers of those meshes in
    // the model.
    [[nodiscard]] std::vector<std::size_t> KeepDrawnMeshes(const nexum::assets::LoadedModel& loaded,
                                                           const std::string& name);
    // Makes the skeleton, the room of the pose and the pose of the reference key, and finds whether some clip
    // has keys. Gives the reference pose, which frames the camera.
    [[nodiscard]] std::vector<nexum::core::DMat4> PreparePose(const nexum::assets::Model& model);
    // Writes to the log what was loaded, and the clips of `posed`, the model whose skeleton gives the pose,
    // that it cannot play; `drawn` are the models whose meshes are drawn.
    void ReportShown(const nexum::assets::LoadedModel& posed,
                     std::span<const nexum::assets::LoadedModel> drawn);
    // Plays `clip` from key 0, with nothing of the tick before.
    void StartClip(std::size_t clip) noexcept;
    // Plays the state at `state`, which the model can play, from key 0, at the speed and with the end of the
    // game.
    void PlayState(std::size_t state) noexcept;
    // The state that plays, or none.
    [[nodiscard]] const StateOfFigure* PlayingState() const noexcept;
    void ReportTicks(nexum::time::Seconds now) noexcept;
    void RunTicks(nexum::time::Seconds frameTime) noexcept;
    [[nodiscard]] nexum::core::Result<void> Draw(nexum::render::TargetSize target);
    // The light of the meshes in the frame drawn: that of a loose model; that of the own player for a
    // character, with the pulse of its hair at the ticks and the part of the frame drawn; or that of the data
    // of a monster. The light of the object, on or off, is the one SetLightOn chose.
    [[nodiscard]] assets::ModelLighting LightingOfFrame() const noexcept;
    // Fills the bones of the scene with the pose of the clip that plays, at the frame drawn.
    [[nodiscard]] nexum::core::Result<std::uint32_t> AddPose(const nexum::animation::Skeleton& skeleton,
                                                             const nexum::assets::ModelClip& clip);
    // How the clip that plays moves, with the end the viewer chose.
    [[nodiscard]] nexum::animation::ClipTiming Timing(const nexum::assets::ModelClip& clip) const noexcept;
    [[nodiscard]] ViewerAnswer OnKey(nexum::platform::Key key, bool repeated) noexcept;
    // The clip after the one that plays, or the one before it, going around: what the arrows choose with a
    // loose model.
    void ChooseNextClip(bool forward) noexcept;
    // The state after the one that plays, or the one before it, going around and skipping those that the
    // model cannot play: what the arrows choose in a figure with states. Without a state playing, the first
    // forward and the last backward.
    void ChooseNextState(bool forward) noexcept;

    nexum::jobs::JobSystem* m_jobs;
    // The folders of textures of every model, or none, for the folder of each model.
    std::vector<std::string> m_textureFolders;
    nexum::debug::Logger* m_log;
    // The model asked, shown or loading, with the queue of its loading.
    FigureOpening m_opening;

    std::optional<nexum::animation::Skeleton> m_skeleton;
    std::vector<DrawnMesh> m_meshes;
    // The state of each mesh of the model, drawn or not.
    std::vector<assets::MeshState> m_meshStates;
    // The pose of the reference key, which a clip without keys shows (the knowledge center, section 7.1).
    std::vector<nexum::core::Mat4> m_referencePose;
    bool m_drawable = false;
    std::vector<nexum::core::Mat4> m_pose;
    std::vector<nexum::animation::PaletteBone> m_palette;
    std::vector<nexum::render::PaletteBone> m_sceneBones;
    std::optional<ViewerCamera> m_camera;
    std::optional<nexum::render::ClipRect> m_sceneArea;

    std::size_t m_clip = 0;
    // The cursor of the last tick, and of the tick before it, which the drawing moves on by α (IV.10).
    nexum::animation::ClipCursor m_cursor;
    nexum::animation::ClipCursor m_cursorBefore;
    // The speed of the last tick: 0 when the clip did not move.
    float m_lastTickSpeed = 0.0F;
    // The speed and the end chosen by hand.
    std::uint32_t m_speedSteps = kStartSpeedSteps;
    nexum::animation::ClipEnd m_end = nexum::animation::ClipEnd::Repeat;
    // The state that plays, and whether its speed and its end were changed by hand since it started.
    std::optional<std::size_t> m_state;
    bool m_speedByHand = false;
    bool m_endByHand = false;
    bool m_paused = false;
    // A tick asked by "." while paused, which the next tick runs.
    bool m_stepAsked = false;
    bool m_dragging = false;
    // The light of a loose model, and the light of the object of every figure.
    assets::ModelLighting m_lighting;
    // How the figure asked last is drawn.
    FigureLook m_look;

    nexum::time::TickClock m_ticks;
    nexum::time::TickDiagnostics m_diagnostics;
    nexum::time::WallTimer m_reportTimer;
    nexum::time::MonotonicClock m_tickStopwatch;
    foundation::TickReportText m_reportText;
    nexum::render::SceneList m_scene;
};

} // namespace mu::viewer
