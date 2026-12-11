#include "Mu/Viewer/ModelViewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/ModelAnimation.hpp"
#include "Nexum/Animation/DisplayedPose.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Debug/Profiler.hpp"

namespace mu::viewer {

namespace animation = nexum::animation;
namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using nexum::time::Seconds;

namespace {

constexpr nexum::debug::LogCategory kViewerCategory{"viewer"};
constexpr nexum::debug::LogCategory kTimeCategory{"time"};
constexpr double kMillisecondsPerSecond = 1000.0;

// The mark of the authoring mode (CA-19 of slice 4), defined only in the development build (the
// CMakeLists.txt of the module). Start writes it in the log, so it is in the bytes of every program that
// carries the viewer, and a test of MuClient checks that the player build does not have it (INV-19).
constexpr std::string_view kAuthoringMark = NEXUM_AUTHORING_MARK;

// "a, b and c", for the names a texture was looked for at.
[[nodiscard]] std::string JoinNames(const std::vector<std::string>& names) {
    std::string joined;
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (index > 0) {
            joined += index + 1 == names.size() ? " and " : ", ";
        }
        joined += names[index];
    }
    return joined;
}

// Writes to the log what the viewer cannot draw of a material that a mesh drawn uses: a texture that is not
// in the cache, and a second copy of its mesh.
void WarnAboutMaterial(nexum::debug::Logger& log, const std::string& model,
                       const nexum::assets::ModelMaterial& material,
                       const nexum::assets::MaterialTexture& texture) {
    if (texture.found.empty()) {
        log.Warning(kViewerCategory,
                    "the texture " + material.texture + " of the model " + model +
                        " is not in the cache, so its meshes show the checkerboard" +
                        (texture.tried.empty() ? std::string(": there was no name to look for")
                                               : ": looked for " + JoinNames(texture.tried)));
    }
    if (assets::AsksForSecondCopy(material.tags)) {
        log.Warning(kViewerCategory, "the texture " + material.texture + " of the model " + model +
                                         " asks for a second copy of its meshes (DC or DT), which the viewer "
                                         "does not draw");
    }
}

// Widens the box to hold the point.
void Hold(ModelBounds& bounds, bool& first, const core::Vec3& point) noexcept {
    if (first) {
        bounds = ModelBounds{.low = point, .high = point};
        first = false;
        return;
    }
    bounds.low = core::Vec3{std::min(bounds.low.x, point.x), std::min(bounds.low.y, point.y),
                            std::min(bounds.low.z, point.z)};
    bounds.high = core::Vec3{std::max(bounds.high.x, point.x), std::max(bounds.high.y, point.y),
                             std::max(bounds.high.z, point.z)};
}

} // namespace

core::Result<std::unique_ptr<ModelViewer>> ModelViewer::Start(nexum::jobs::JobSystem& jobs,
                                                              nexum::assets::ModelLoader& loader,
                                                              nexum::assets::ModelRequest request,
                                                              std::string name, nexum::debug::Logger& log,
                                                              Seconds now) {
    log.Info(kViewerCategory, kAuthoringMark);
    if (auto started = loader.Start(std::move(request)); !started) {
        return core::MakeError("could not start loading the model " + name + ": " + started.error().message);
    }
    return std::make_unique<ModelViewer>(jobs, loader, std::move(name), log, now);
}

ModelViewer::ModelViewer(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader, std::string name,
                         nexum::debug::Logger& log, Seconds now)
    : m_jobs(&jobs), m_loader(&loader), m_name(std::move(name)), m_log(&log),
      m_reportTimer(now, kReportPeriod), m_scene(kBackground) {
    UpdateTitle();
}

ModelViewer::~ModelViewer() {
    if (m_model) {
        m_loader->Release(*m_model);
    }
}

float ModelViewer::Speed() const noexcept {
    return static_cast<float>(m_speedSteps) * kSpeedStep;
}

core::Result<void> ModelViewer::Frame(Seconds now, Seconds frameTime, render::TargetSize target) {
    // 1. Input: the events reach the viewer before the frame, through OnEvent.
    // 3. Wall timers: the reports of the ticks.
    ReportTicks(now);
    // 4. Finished loads: the jobs that ended, and what was read sent to the GPU within its budget.
    if (!m_model) {
        if (auto moved = MoveLoadingOn(); !moved) {
            return moved;
        }
    }
    // 5. Fixed ticks.
    RunTicks(frameTime);
    // 6. Drawing, which only reads.
    auto drawn = Draw(target);
    UpdateTitle();
    return drawn;
}

core::Result<void> ModelViewer::MoveLoadingOn() {
    m_jobs->Poll();
    if (m_loader->Step() != nexum::assets::LoadState::Done) {
        return {};
    }
    auto loaded = m_loader->Take();
    if (!loaded) {
        return tl::unexpected(loaded.error());
    }
    return Show(std::move(*loaded));
}

core::Result<void> ModelViewer::Show(nexum::assets::LoadedModel loaded) {
    const nexum::assets::Model& model = loaded.model;
    std::vector<bool> warned(model.materials.size(), false);
    std::vector<std::size_t> drawnMeshes;
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        // A mesh without vertices or triangles has nothing to draw, and was not sent.
        if (loaded.meshes[index] == render::MeshHandle{}) {
            continue;
        }
        const std::uint16_t materialIndex = model.meshes[index].material;
        const nexum::assets::ModelMaterial& material = model.materials[materialIndex];
        const nexum::assets::MaterialTexture& texture = loaded.materials[materialIndex];
        const assets::MeshState state = assets::StateOfMesh(
            material.tags, assets::MeshTexture{.hasAlpha = texture.hasAlpha, .hasHoles = texture.hasHoles},
            m_lighting.alpha);
        if (state == assets::MeshState::LeftOut) {
            continue;
        }
        if (!warned[materialIndex]) {
            WarnAboutMaterial(*m_log, m_name, material, texture);
            warned[materialIndex] = true;
        }
        m_meshes.push_back(
            DrawnMesh{.mesh = loaded.meshes[index], .texture = texture.texture, .state = state});
        drawnMeshes.push_back(index);
    }
    if (m_meshes.size() > render::SceneList::kMaxDraws) {
        const std::size_t count = m_meshes.size();
        m_meshes.clear();
        m_loader->Release(loaded);
        return core::MakeError("the model " + m_name + " has " + std::to_string(count) +
                               " meshes to draw, but a scene holds at most " +
                               std::to_string(render::SceneList::kMaxDraws));
    }

    const std::size_t bones = model.bones.size();
    m_skeleton.emplace(model.bones);
    m_pose.resize(bones);
    m_palette.resize(bones);
    m_sceneBones.resize(bones);
    // The reference pose frames the camera, and a clip without keys shows it. When no clip has keys, the
    // model is not drawn, rather than with its bones at the identity (the knowledge center, section 7.1).
    m_drawable = animation::ReferenceKey(model.clips).has_value();
    std::vector<core::DMat4> reference(bones);
    animation::ReferencePose(*m_skeleton, model.clips, reference);
    m_referencePose.resize(bones);
    for (std::size_t bone = 0; bone < bones; ++bone) {
        m_referencePose[bone] = core::Mat4(reference[bone]);
    }
    ModelBounds bounds;
    bool first = true;
    for (const std::size_t index : drawnMeshes) {
        for (const nexum::assets::ModelVertex& vertex : model.meshes[index].vertices) {
            Hold(bounds, first, core::Vec3(animation::PlacedPosition(reference, vertex)));
        }
    }
    m_camera.emplace(bounds);

    const double milliseconds = m_loadingClock.Elapsed().count() * kMillisecondsPerSecond;
    m_log->Info(kViewerCategory,
                "loaded the model " + m_name + " in " + std::to_string(std::lround(milliseconds)) +
                    " ms: " + std::to_string(m_meshes.size()) + " of " + std::to_string(model.meshes.size()) +
                    " meshes drawn, " + std::to_string(loaded.textures.size()) + " textures, " +
                    std::to_string(model.clips.size()) + " clips");
    if (!m_drawable) {
        m_log->Warning(kViewerCategory, "no clip of the model " + m_name + " has keys, so it is not drawn");
    }
    m_model.emplace(std::move(loaded));
    m_clip = 0;
    m_cursor = {};
    m_cursorBefore = {};
    m_lastTickSpeed = 0.0F;
    return {};
}

void ModelViewer::ReportTicks(Seconds now) noexcept {
    if (!m_reportTimer.Fire(now)) {
        return;
    }
    m_log->Info(kTimeCategory, m_reportText.Format(m_diagnostics.TakeReport()));
}

void ModelViewer::RunTicks(Seconds frameTime) noexcept {
    const nexum::time::FrameTicks frame = m_ticks.AdvanceFrame(frameTime);
    for (std::uint32_t tick = 0; tick < frame.count; ++tick) {
        NEXUM_PROFILE_SCOPE("tick");
        const Seconds started = m_tickStopwatch.Elapsed();
        m_cursorBefore = m_cursor;
        m_lastTickSpeed = 0.0F;
        if (m_model && m_drawable && (!m_paused || m_stepAsked)) {
            m_stepAsked = false;
            const float speed = Speed();
            animation::AdvanceCursor(m_cursor, speed, Timing(m_model->model.clips[m_clip]));
            m_lastTickSpeed = speed;
        }
        m_diagnostics.RecordTickTime(m_tickStopwatch.Elapsed() - started);
    }
    m_diagnostics.RecordFrame(frameTime, frame);
}

animation::ClipTiming ModelViewer::Timing(const nexum::assets::ModelClip& clip) const noexcept {
    return animation::ClipTiming{.keyCount = clip.keyCount,
                                 .lockRootXY = clip.lockRootXY,
                                 .end = m_end,
                                 .endNotice = 0.0F,
                                 .rules = assets::kModelClipRules};
}

core::Result<void> ModelViewer::Draw(render::TargetSize target) {
    NEXUM_PROFILE_SCOPE("draw");
    m_scene.Reset(kBackground);
    if (!m_model || !m_skeleton || !m_camera || !m_drawable) {
        return {};
    }
    const float aspect = target.width == 0 || target.height == 0
                             ? 1.0F
                             : static_cast<float>(target.width) / static_cast<float>(target.height);
    m_scene.SetViewProjection(m_camera->ViewProjection(aspect));
    m_scene.SetLight(assets::kModelLight);
    const auto firstBone = AddPose(*m_skeleton, m_model->model.clips[m_clip]);
    if (!firstBone) {
        return tl::unexpected(firstBone.error());
    }
    for (const DrawnMesh& drawn : m_meshes) {
        const assets::MeshDrawing drawing = assets::DrawingOfMesh(drawn.state, m_lighting);
        if (auto added = m_scene.Add(render::MeshDraw{.mesh = drawn.mesh,
                                                      .texture = drawn.texture,
                                                      .firstBone = *firstBone,
                                                      .light = drawing.light,
                                                      .material = drawing.material});
            !added) {
            return added;
        }
    }
    return {};
}

core::Result<std::uint32_t> ModelViewer::AddPose(const animation::Skeleton& skeleton,
                                                 const nexum::assets::ModelClip& clip) {
    if (clip.keyCount == 0) {
        std::ranges::copy(m_referencePose, m_pose.begin());
    } else {
        // Between two ticks, the cursor moves on by α (IV.10). A tick that did not move the clip, before the
        // first tick, while paused or at the speed 0, is drawn as it is: a frame moved by 0 from key 0 would
        // jump to N − 1, as a tick does in the original (kModelClipRules), and the pose would jump between
        // two ticks that do not move.
        const animation::ClipCursor drawn =
            m_lastTickSpeed > 0.0F ? animation::CursorBetweenTicks(m_cursorBefore, m_lastTickSpeed,
                                                                   Timing(clip), m_ticks.Alpha())
                                   : m_cursor;
        animation::DisplayedPose(skeleton, clip, drawn, assets::kModelClipRules, m_pose);
    }
    // The model stands at the origin of the world.
    animation::WritePalette(m_pose, core::Mat4{1.0F}, m_palette);
    for (std::size_t bone = 0; bone < m_palette.size(); ++bone) {
        m_sceneBones[bone].rows = m_palette[bone].rows;
    }
    return m_scene.AddBones(m_sceneBones);
}

ViewerAnswer ModelViewer::OnEvent(const platform::Event& event) noexcept {
    switch (event.kind) {
    case platform::EventKind::KeyPressed:
        return OnKey(event.key, event.repeated);
    case platform::EventKind::MouseButtonPressed:
        if (event.button == platform::MouseButton::Left) {
            m_dragging = true;
        }
        break;
    case platform::EventKind::MouseButtonReleased:
        if (event.button == platform::MouseButton::Left) {
            m_dragging = false;
        }
        break;
    case platform::EventKind::PointerMoved:
        if (m_dragging && m_camera) {
            m_camera->Turn(event.motion);
        }
        break;
    case platform::EventKind::WheelTurned:
        if (m_camera) {
            m_camera->Zoom(event.wheel.y);
        }
        break;
    default:
        break;
    }
    return ViewerAnswer::Continue;
}

ViewerAnswer ModelViewer::OnKey(platform::Key key, bool repeated) noexcept {
    using platform::Key;
    // The keys that a held key repeats.
    switch (key) {
    case Key::Escape:
        return ViewerAnswer::Close;
    case Key::Right:
        ChangeClip(true);
        return ViewerAnswer::Continue;
    case Key::Left:
        ChangeClip(false);
        return ViewerAnswer::Continue;
    case Key::Equals:
    case Key::KeypadPlus:
        m_speedSteps = std::min(m_speedSteps + 1, kMostSpeedSteps);
        return ViewerAnswer::Continue;
    case Key::Minus:
    case Key::KeypadMinus:
        m_speedSteps = m_speedSteps == 0 ? 0 : m_speedSteps - 1;
        return ViewerAnswer::Continue;
    case Key::Period:
        m_stepAsked = m_paused;
        return ViewerAnswer::Continue;
    default:
        break;
    }
    // The keys that switch something on and off, once for each press.
    if (repeated) {
        return ViewerAnswer::Continue;
    }
    switch (key) {
    case Key::Space:
        m_paused = !m_paused;
        m_stepAsked = false;
        break;
    case Key::E:
        m_end =
            m_end == animation::ClipEnd::Repeat ? animation::ClipEnd::StopAtEnd : animation::ClipEnd::Repeat;
        break;
    case Key::L:
        m_lighting.lightOn = !m_lighting.lightOn;
        break;
    case Key::Home:
        if (m_camera) {
            m_camera->Reset();
        }
        break;
    default:
        break;
    }
    return ViewerAnswer::Continue;
}

void ModelViewer::ChangeClip(bool next) noexcept {
    if (!m_model || m_model->model.clips.empty()) {
        return;
    }
    const std::size_t count = m_model->model.clips.size();
    m_clip = next ? (m_clip + 1) % count : (m_clip + count - 1) % count;
    // The new clip starts at key 0, without blending with the one before (TD-0054).
    m_cursor = {};
    m_cursorBefore = {};
    m_lastTickSpeed = 0.0F;
    m_stepAsked = false;
}

void ModelViewer::UpdateTitle() noexcept {
    ViewerStatus status{.model = m_name,
                        .loading = !m_model,
                        .drawable = m_drawable,
                        .clip = m_clip,
                        .clipCount = 0,
                        .keyCount = 0,
                        .frame = m_cursor.frame,
                        .speed = Speed(),
                        .end = m_end,
                        .paused = m_paused,
                        .lightOn = m_lighting.lightOn};
    if (m_model && !m_model->model.clips.empty()) {
        status.clipCount = m_model->model.clips.size();
        status.keyCount = m_model->model.clips[m_clip].keyCount;
    }
    m_title = m_titleText.Format(status);
}

} // namespace mu::viewer
