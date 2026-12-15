#pragma once

// The screen of the model viewer, only in the development build (the plan of slice 4, "O visualizador"): a
// model of the cache, loaded by a worker while the screen shows only its background, then drawn with its
// textures and playing its clips. It starts without a model, and opens one model at a time, in place of the
// one before (the plan of slice 5, "Trocar de modelo"). What the viewer does is in its commands, in one place
// (the plan of slice 5, "O visualizador com os painéis"): the keyboard calls them, and the panels of the
// authoring shell call the same ones. The mouse moves the camera in the scene:
//
//   left button and drag   turns the camera around the model
//   wheel                  nearer and farther
//   → and ←                next and previous clip (ChooseClip); the new one starts at key 0, without blending
//   Space                  pause and go on (SetPaused)
//   .                      while paused, one tick (StepOneTick)
//   + and -                the speed 0.05 key per tick higher or lower, from 0 to 5 (SetSpeedSteps)
//   E                      the end of the clip: Repeat or Stop at the end (SetEnd)
//   L                      the factor of the direction of the light on and off (SetLightOn)
//   Home                   the camera back to where it started (ResetCamera)
//   Esc                    closes the viewer
//
// The rules of MU come from Mu/Assets (the state and the light of each mesh) and from the knowledge center
// (the clips of 0 or 1 key, its spec of the animations, section 7.1). The rest is the viewer's own and
// provisional: the speed it chooses (TD-0055), the change of clip without blending (TD-0054) and the keys
// fixed in the code (TD-0053). The title of the window is fixed: what the viewer shows is in the getters, for
// the panels.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Foundation/TickReportText.hpp"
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

// The speed of a clip, in keys per tick: it starts at 0.25 and moves by steps of 0.05, from 0 to 5. The game
// takes the speed of each action from its data (ADR 0037), which the viewer does not have yet (TD-0055).
inline constexpr std::uint32_t kStartSpeedSteps = 5;
inline constexpr std::uint32_t kMostSpeedSteps = 100;
inline constexpr float kSpeedStep = 0.05F;

// What the viewer answers after an event.
enum class ViewerAnswer : std::uint8_t { Continue, Close };

// A model that the viewer could not open, and why.
struct OpenFailure {
    // The name of the model, as Open took it.
    std::string name;
    // The reason, which names the file: a model or a texture that is not valid, a file that cannot be read,
    // the GPU refusing a mesh or a texture, a model with more meshes than a scene draws, or the workers
    // refusing its loading.
    std::string reason;
};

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
    // Gives the meshes and the textures of the model shown back to the loader.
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
    // a path of the cache (mu::assets::ModelPathOfName), which changes nothing.
    [[nodiscard]] nexum::core::Result<void> Open(std::string_view name);
    // Plays the clip of the model numbered `clip`, counted from 0, from its key 0 and without blending with
    // the one before (TD-0054), as the arrows do; a tick asked by StepOneTick is forgotten. A clip the model
    // does not have changes nothing.
    void ChooseClip(std::size_t clip) noexcept;
    // Holds the clip where it is, or lets it go on. Either way, a tick asked by StepOneTick is forgotten.
    void SetPaused(bool paused) noexcept;
    // While paused, the next tick moves the clip, and only that one; without the pause, it does nothing.
    void StepOneTick() noexcept;
    // The speed, in steps of kSpeedStep keys per tick; more than kMostSpeedSteps counts as kMostSpeedSteps.
    void SetSpeedSteps(std::uint32_t steps) noexcept;
    // How the clip ends: Repeat or StopAtEnd.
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

    // Whether a model was asked and is not shown yet: one that loads, or one that waits for another to load.
    [[nodiscard]] bool Loading() const noexcept;
    // Whether a model is shown.
    [[nodiscard]] bool ModelShown() const noexcept { return m_model.has_value(); }
    // The name of the model the viewer opened last, shown, loading, waiting or that could not be opened, as
    // Open took it; empty before the first.
    [[nodiscard]] std::string_view ModelName() const noexcept;
    // The last model that could not be opened since the last Open that took a name, and why; nothing when
    // none failed. A model that failed while another waited for it stays here while the other one loads.
    [[nodiscard]] const std::optional<OpenFailure>& Failure() const noexcept { return m_failure; }
    [[nodiscard]] const nexum::time::TickClock& Ticks() const noexcept { return m_ticks; }
    // The clips of the model shown, in their order; none without a model.
    [[nodiscard]] std::span<const nexum::assets::ModelClip> Clips() const noexcept;
    // The model shown, as the loader gave it, with its meshes and its textures on the GPU, for the inspector
    // of the model; nothing without a model shown.
    [[nodiscard]] const nexum::assets::LoadedModel* Shown() const noexcept {
        return m_model ? &*m_model : nullptr;
    }
    // The state of each mesh of the model shown, in its order, as the viewer draws it
    // (mu::assets::StateOfMesh): a mesh LeftOut is not drawn, and neither is a mesh with nothing to draw,
    // whose handle is empty (LoadedModel::meshes), whatever its state; none without a model.
    [[nodiscard]] std::span<const assets::MeshState> MeshStates() const noexcept;
    [[nodiscard]] std::size_t Clip() const noexcept { return m_clip; }
    [[nodiscard]] nexum::animation::ClipCursor Cursor() const noexcept { return m_cursor; }
    [[nodiscard]] std::uint32_t SpeedSteps() const noexcept { return m_speedSteps; }
    [[nodiscard]] float Speed() const noexcept;
    [[nodiscard]] nexum::animation::ClipEnd End() const noexcept { return m_end; }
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

    // A model that Open took: its name, the request of its loading, and the folders where its textures are
    // looked for, in their order.
    struct AskedModel {
        std::string name;
        nexum::assets::ModelRequest request;
        std::vector<std::string> textureFolders;
    };

    // The model of `name`, with its textures looked for in the folders of the viewer, or in its own folder.
    // Refuses a name that does not make a path of the cache.
    [[nodiscard]] nexum::core::Result<AskedModel> Ask(std::string_view name) const;
    // Gives the model to the loader, which is Idle, and writes to the log where its textures are looked for.
    // A loader that refuses it fails the model.
    void StartLoading(AskedModel model);
    // The model of m_name could not be opened: writes to the log why, and keeps it for Failure.
    void Fail(std::string reason);
    // Gives the meshes and the textures of the model shown back to the loader, and leaves the screen with
    // only its background, which Show expects.
    void GiveModelBack() noexcept;
    // Moves the loading on, and takes the model once it is on the GPU: to show it, or to give it back when
    // another model waits for its turn. A model that did not load, or that cannot be shown, fails, and the
    // model that waited starts loading.
    void MoveLoadingOn();
    // Gets the model ready to be drawn: its meshes, its skeleton and the room of its pose, and the camera;
    // then writes to the log what was loaded, and plays its first clip.
    [[nodiscard]] nexum::core::Result<void> Show(nexum::assets::LoadedModel loaded);
    // Keeps the state of each mesh of the model, and the meshes that the viewer draws, each with its state,
    // and writes to the log what it cannot draw of their materials. Gives the numbers of those meshes in the
    // model.
    [[nodiscard]] std::vector<std::size_t> KeepDrawnMeshes(const nexum::assets::LoadedModel& loaded);
    // Makes the skeleton, the room of the pose and the pose of the reference key, and finds whether some clip
    // has keys. Gives the reference pose, which frames the camera.
    [[nodiscard]] std::vector<nexum::core::DMat4> PreparePose(const nexum::assets::Model& model);
    // Writes to the log what was loaded, and the clips that it cannot play.
    void ReportShown(const nexum::assets::LoadedModel& loaded);
    // Plays `clip` from key 0, with nothing of the tick before.
    void StartClip(std::size_t clip) noexcept;
    void ReportTicks(nexum::time::Seconds now) noexcept;
    void RunTicks(nexum::time::Seconds frameTime) noexcept;
    [[nodiscard]] nexum::core::Result<void> Draw(nexum::render::TargetSize target);
    // Fills the bones of the scene with the pose of the clip that plays, at the frame drawn.
    [[nodiscard]] nexum::core::Result<std::uint32_t> AddPose(const nexum::animation::Skeleton& skeleton,
                                                             const nexum::assets::ModelClip& clip);
    // How the clip that plays moves, with the end the viewer chose.
    [[nodiscard]] nexum::animation::ClipTiming Timing(const nexum::assets::ModelClip& clip) const noexcept;
    [[nodiscard]] ViewerAnswer OnKey(nexum::platform::Key key, bool repeated) noexcept;
    // The clip after the one that plays, or the one before it, going around: what the arrows choose.
    void ChooseNextClip(bool forward) noexcept;

    nexum::jobs::JobSystem* m_jobs;
    nexum::assets::ModelLoader* m_loader;
    // The folders of textures of every model, or none, for the folder of each model.
    std::vector<std::string> m_textureFolders;
    nexum::debug::Logger* m_log;
    // The model shown, or the one that loads.
    std::string m_name;
    // The model asked while another one loads, which starts loading when that one ends.
    std::optional<AskedModel> m_waiting;
    std::optional<OpenFailure> m_failure;
    // From the start of the loading to the model shown, for the log.
    nexum::time::MonotonicClock m_loadingClock;

    std::optional<nexum::assets::LoadedModel> m_model;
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
    std::uint32_t m_speedSteps = kStartSpeedSteps;
    nexum::animation::ClipEnd m_end = nexum::animation::ClipEnd::Repeat;
    bool m_paused = false;
    // A tick asked by "." while paused, which the next tick runs.
    bool m_stepAsked = false;
    bool m_dragging = false;
    assets::ModelLighting m_lighting;

    nexum::time::TickClock m_ticks;
    nexum::time::TickDiagnostics m_diagnostics;
    nexum::time::WallTimer m_reportTimer;
    nexum::time::MonotonicClock m_tickStopwatch;
    foundation::TickReportText m_reportText;
    nexum::render::SceneList m_scene;
};

} // namespace mu::viewer
