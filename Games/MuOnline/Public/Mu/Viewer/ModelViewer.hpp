#pragma once

// The screen of the model viewer, only in the development build (the plan of slice 4, "O visualizador"): a
// model of the cache, loaded by a worker while the screen shows only its background, then drawn with its
// textures and playing its clips, commanded by the keyboard and the mouse:
//
//   left button and drag   turns the camera around the model
//   wheel                  nearer and farther
//   → and ←                next and previous clip; the new one starts at key 0, without blending
//   Space                  pause and go on
//   .                      while paused, one tick
//   + and -                the speed 0.05 key per tick higher or lower, from 0 to 5
//   E                      the end of the clip: Repeat or Stop at the end
//   L                      the factor of the direction of the light on and off
//   Home                   the camera back to where it started
//   Esc                    closes the viewer
//
// The rules of MU come from Mu/Assets (the state and the light of each mesh) and from the knowledge center
// (the clips of 0 or 1 key, its spec of the animations, section 7.1). The rest is the viewer's own and
// provisional: the speed it chooses (TD-0055), the change of clip without blending (TD-0054), the keys fixed
// in the code (TD-0053) and the title as its only text (TD-0052).

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Foundation/TickReportText.hpp"
#include "Mu/Viewer/ViewerCamera.hpp"
#include "Mu/Viewer/ViewerTitle.hpp"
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

class ModelViewer {
public:
    // The wall time between two reports of the tick loop in the log, with the times of the frames.
    static constexpr nexum::time::Seconds kReportPeriod{5.0};

    // Starts loading the model of the request, whose name is the path of the model in the cache, and which
    // `name` gives as --model does (monster/monster01). The job system, the loader and `log` must outlive the
    // viewer; the loader must be Idle.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<ModelViewer>>
    Start(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader,
          nexum::assets::ModelRequest request, std::string name, nexum::debug::Logger& log,
          nexum::time::Seconds now);

    ModelViewer(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader, std::string name,
                nexum::debug::Logger& log, nexum::time::Seconds now);
    ModelViewer(const ModelViewer&) = delete;
    ModelViewer& operator=(const ModelViewer&) = delete;
    ModelViewer(ModelViewer&&) = delete;
    ModelViewer& operator=(ModelViewer&&) = delete;
    // Gives the meshes and the textures of the model back to the loader.
    ~ModelViewer();

    // One frame, in the order of III.4 of the reference spec: the loads that ended (the jobs completed, and
    // what was read sent to the GPU within its budget), the ticks, and then the drawing, which only reads.
    // `now` is the monotonic time of the frame, for the reports, `frameTime` the time since the frame before,
    // and `target` the size in pixels of what the frame is drawn into. A model that could not be loaded ends
    // the viewer with the reason, which names the file. Once the model is shown, a frame never asks for
    // memory (INV-13), but for the report of the ticks every kReportPeriod.
    [[nodiscard]] nexum::core::Result<void> Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime,
                                                  nexum::render::TargetSize target);

    // A key, a button, a move of the pointer or a turn of the wheel; the other events change nothing. A key
    // that the system sends again because it is held only repeats the clip and the speed.
    [[nodiscard]] ViewerAnswer OnEvent(const nexum::platform::Event& event) noexcept;

    // What the last frame draws, for WindowTarget::PresentScene or OffscreenTarget::DrawScene.
    [[nodiscard]] const nexum::render::SceneList& Scene() const noexcept { return m_scene; }

    // The title of the window after the last frame.
    [[nodiscard]] std::string_view Title() const noexcept { return m_title; }

    [[nodiscard]] bool Loading() const noexcept { return !m_model; }
    [[nodiscard]] const nexum::time::TickClock& Ticks() const noexcept { return m_ticks; }
    [[nodiscard]] std::size_t Clip() const noexcept { return m_clip; }
    [[nodiscard]] nexum::animation::ClipCursor Cursor() const noexcept { return m_cursor; }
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

    // Moves the loading on, and takes the model once it is on the GPU.
    [[nodiscard]] nexum::core::Result<void> MoveLoadingOn();
    // Gets the model ready to be drawn: its skeleton, its meshes, the room of its pose and the camera.
    [[nodiscard]] nexum::core::Result<void> Show(nexum::assets::LoadedModel loaded);
    void ReportTicks(nexum::time::Seconds now) noexcept;
    void RunTicks(nexum::time::Seconds frameTime) noexcept;
    [[nodiscard]] nexum::core::Result<void> Draw(nexum::render::TargetSize target);
    // Fills the bones of the scene with the pose of the clip that plays, at the frame drawn.
    [[nodiscard]] nexum::core::Result<std::uint32_t> AddPose(const nexum::animation::Skeleton& skeleton,
                                                             const nexum::assets::ModelClip& clip);
    // How the clip that plays moves, with the end the viewer chose.
    [[nodiscard]] nexum::animation::ClipTiming Timing(const nexum::assets::ModelClip& clip) const noexcept;
    [[nodiscard]] ViewerAnswer OnKey(nexum::platform::Key key, bool repeated) noexcept;
    void ChangeClip(bool next) noexcept;
    void UpdateTitle() noexcept;

    nexum::jobs::JobSystem* m_jobs;
    nexum::assets::ModelLoader* m_loader;
    std::string m_name;
    nexum::debug::Logger* m_log;
    // From the start of the loading to the model shown, for the log.
    nexum::time::MonotonicClock m_loadingClock;

    std::optional<nexum::assets::LoadedModel> m_model;
    std::optional<nexum::animation::Skeleton> m_skeleton;
    std::vector<DrawnMesh> m_meshes;
    // The pose of the reference key, which a clip without keys shows (the knowledge center, section 7.1).
    std::vector<nexum::core::Mat4> m_referencePose;
    bool m_drawable = false;
    std::vector<nexum::core::Mat4> m_pose;
    std::vector<nexum::animation::PaletteBone> m_palette;
    std::vector<nexum::render::PaletteBone> m_sceneBones;
    std::optional<ViewerCamera> m_camera;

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
    ViewerTitle m_titleText;
    std::string_view m_title;
};

} // namespace mu::viewer
