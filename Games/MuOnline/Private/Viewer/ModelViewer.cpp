#include "Mu/Viewer/ModelViewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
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

// The title of the window of the viewer (the plan of slice 5, "O título fixo"), in English as the other texts
// of the program.
constexpr std::string_view kTitle = "Nexum: model viewer";

// "textures/a", "textures/a, then textures/b": the folders of textures, in the order they are looked at.
[[nodiscard]] std::string InOrder(const std::vector<std::string>& folders) {
    std::string text;
    for (std::size_t index = 0; index < folders.size(); ++index) {
        text += index == 0 ? "" : ", then ";
        text += folders[index];
    }
    return text;
}

// "a, b and c", for the names a texture was looked for at, and the numbers of the clips without keys.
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

// The box around the meshes drawn, placed in the reference pose, which the camera frames.
[[nodiscard]] ModelBounds BoundsOf(const nexum::assets::Model& model,
                                   std::span<const std::size_t> drawnMeshes,
                                   std::span<const core::DMat4> reference) {
    ModelBounds bounds;
    bool first = true;
    for (const std::size_t index : drawnMeshes) {
        for (const nexum::assets::ModelVertex& vertex : model.meshes[index].vertices) {
            Hold(bounds, first, core::Vec3(animation::PlacedPosition(reference, vertex)));
        }
    }
    return bounds;
}

// The part of `area` inside the target; nothing without an area, or when none of it is inside.
[[nodiscard]] std::optional<render::ClipRect> CutToTarget(const std::optional<render::ClipRect>& area,
                                                          render::TargetSize target) noexcept {
    if (!area) {
        return std::nullopt;
    }
    const std::int64_t left = std::max<std::int64_t>(area->x, 0);
    const std::int64_t top = std::max<std::int64_t>(area->y, 0);
    const std::int64_t right = std::min<std::int64_t>(std::int64_t{area->x} + area->width, target.width);
    const std::int64_t bottom = std::min<std::int64_t>(std::int64_t{area->y} + area->height, target.height);
    if (right <= left || bottom <= top) {
        return std::nullopt;
    }
    return render::ClipRect{.x = static_cast<std::int32_t>(left),
                            .y = static_cast<std::int32_t>(top),
                            .width = static_cast<std::int32_t>(right - left),
                            .height = static_cast<std::int32_t>(bottom - top)};
}

} // namespace

std::unique_ptr<ModelViewer> ModelViewer::Start(nexum::jobs::JobSystem& jobs,
                                                nexum::assets::ModelLoader& loader,
                                                std::vector<std::string> textureFolders,
                                                nexum::debug::Logger& log, Seconds now) {
    log.Info(kViewerCategory, kAuthoringMark);
    return std::make_unique<ModelViewer>(jobs, loader, std::move(textureFolders), log, now);
}

ModelViewer::ModelViewer(nexum::jobs::JobSystem& jobs, nexum::assets::ModelLoader& loader,
                         std::vector<std::string> textureFolders, nexum::debug::Logger& log, Seconds now)
    : m_jobs(&jobs), m_loader(&loader), m_textureFolders(std::move(textureFolders)), m_log(&log),
      m_reportTimer(now, kReportPeriod), m_scene(kBackground) {}

ModelViewer::~ModelViewer() {
    GiveModelBack();
}

core::Result<void> ModelViewer::Open(std::string_view name) {
    auto asked = Ask(name);
    if (!asked) {
        return tl::unexpected(asked.error());
    }
    GiveModelBack();
    m_failure.reset();
    // The loader loads one model at a time: the new one waits for its turn, in place of one that waited.
    if (m_loader->State() != nexum::assets::LoadState::Idle) {
        m_log->Info(kViewerCategory,
                    "the model " + asked->name + " waits for the loading of the model " + m_name + " to end");
        m_waiting.emplace(std::move(*asked));
        return {};
    }
    StartLoading(std::move(*asked));
    return {};
}

core::Result<ModelViewer::AskedModel> ModelViewer::Ask(std::string_view name) const {
    auto path = assets::ModelPathOfName(name, "the viewer");
    if (!path) {
        return tl::unexpected(path.error());
    }
    std::vector<std::string> folders = m_textureFolders.empty()
                                           ? std::vector<std::string>{assets::TextureFolderOfModel(name)}
                                           : m_textureFolders;
    // The search runs on a worker, so it keeps its own copy of the folders.
    nexum::assets::ModelRequest request{.model = std::move(*path),
                                        .textureNames = [folders](std::string_view texture) {
                                            return assets::TexturePathsIn(folders, texture);
                                        }};
    return AskedModel{
        .name = std::string(name), .request = std::move(request), .textureFolders = std::move(folders)};
}

void ModelViewer::StartLoading(AskedModel model) {
    m_name = std::move(model.name);
    m_log->Info(kViewerCategory, "loading the model " + m_name + ", with its textures looked for in " +
                                     InOrder(model.textureFolders));
    m_loadingClock = nexum::time::MonotonicClock{};
    if (auto started = m_loader->Start(std::move(model.request)); !started) {
        Fail(std::move(started.error().message));
    }
}

void ModelViewer::Fail(std::string reason) {
    m_log->Warning(kViewerCategory, "could not open the model " + m_name + ": " + reason);
    m_failure = OpenFailure{.name = m_name, .reason = std::move(reason)};
}

void ModelViewer::GiveModelBack() noexcept {
    if (m_model) {
        m_loader->Release(*m_model);
        m_model.reset();
    }
    m_meshes.clear();
    m_meshStates.clear();
    m_skeleton.reset();
    m_camera.reset();
    m_drawable = false;
    // The scene of the last frame may still name the meshes given back.
    m_scene.Reset(kBackground);
}

bool ModelViewer::Loading() const noexcept {
    return m_loader->State() != nexum::assets::LoadState::Idle || m_waiting.has_value();
}

std::string_view ModelViewer::ModelName() const noexcept {
    return m_waiting ? std::string_view(m_waiting->name) : std::string_view(m_name);
}

std::span<const nexum::assets::ModelClip> ModelViewer::Clips() const noexcept {
    if (!m_model) {
        return {};
    }
    return m_model->model.clips;
}

std::span<const assets::MeshState> ModelViewer::MeshStates() const noexcept {
    if (!m_model) {
        return {};
    }
    return m_meshStates;
}

float ModelViewer::Speed() const noexcept {
    return static_cast<float>(m_speedSteps) * kSpeedStep;
}

std::string_view ModelViewer::Title() const noexcept {
    return kTitle;
}

core::Result<void> ModelViewer::Frame(Seconds now, Seconds frameTime, render::TargetSize target) {
    // 1. Input: the events reach the viewer before the frame, through OnEvent.
    // 3. Wall timers: the reports of the ticks.
    ReportTicks(now);
    // 4. Finished loads: every job of the program that ended, such as the reading of the list of models, and
    // what was read sent to the GPU within its budget.
    m_jobs->Poll();
    if (Loading()) {
        MoveLoadingOn();
    }
    // 5. Fixed ticks.
    RunTicks(frameTime);
    // 6. Drawing, which only reads.
    return Draw(target);
}

void ModelViewer::MoveLoadingOn() {
    if (m_loader->Step() != nexum::assets::LoadState::Done) {
        return;
    }
    auto loaded = m_loader->Take();
    if (!loaded) {
        Fail(std::move(loaded.error().message));
    } else if (m_waiting) {
        // The model that waited takes the loader, and the one that loaded goes back to it without being
        // shown.
        m_loader->Release(*loaded);
        m_log->Info(kViewerCategory, "gave the model " + m_name + " back without showing it, for the model " +
                                         m_waiting->name + " asked while it loaded");
    } else if (auto shown = Show(std::move(*loaded)); !shown) {
        Fail(std::move(shown.error().message));
    }
    // A model that waited loads after the one before, whether that one loaded or not.
    if (m_waiting) {
        AskedModel waiting = std::move(*m_waiting);
        m_waiting.reset();
        StartLoading(std::move(waiting));
    }
}

core::Result<void> ModelViewer::Show(nexum::assets::LoadedModel loaded) {
    const std::vector<std::size_t> drawnMeshes = KeepDrawnMeshes(loaded);
    if (m_meshes.size() > render::SceneList::kMaxDraws) {
        const std::size_t count = m_meshes.size();
        m_meshes.clear();
        m_meshStates.clear();
        m_loader->Release(loaded);
        return core::MakeError("the model " + m_name + " has " + std::to_string(count) +
                               " meshes to draw, but a scene holds at most " +
                               std::to_string(render::SceneList::kMaxDraws));
    }
    const std::vector<core::DMat4> reference = PreparePose(loaded.model);
    m_camera.emplace(BoundsOf(loaded.model, drawnMeshes, reference));
    ReportShown(loaded);
    m_model.emplace(std::move(loaded));
    StartClip(0);
    return {};
}

std::vector<std::size_t> ModelViewer::KeepDrawnMeshes(const nexum::assets::LoadedModel& loaded) {
    const nexum::assets::Model& model = loaded.model;
    std::vector<bool> warned(model.materials.size(), false);
    std::vector<std::size_t> drawnMeshes;
    m_meshStates.clear();
    m_meshStates.reserve(model.meshes.size());
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        const std::uint16_t materialIndex = model.meshes[index].material;
        const nexum::assets::ModelMaterial& material = model.materials[materialIndex];
        const nexum::assets::MaterialTexture& texture = loaded.materials[materialIndex];
        // A loose model has no data, so no mesh is hidden or glows by the data.
        const assets::MeshState state = assets::StateOfMesh(
            assets::MeshOfModel{
                .index = index,
                .texture = materialIndex,
                .tags = material.tags,
                .file = assets::MeshTexture{.hasAlpha = texture.hasAlpha, .hasHoles = texture.hasHoles}},
            m_lighting.alpha, assets::MeshesOfData{});
        m_meshStates.push_back(state);
        // A mesh without vertices or triangles has nothing to draw, and was not sent.
        if (loaded.meshes[index] == render::MeshHandle{} || state == assets::MeshState::LeftOut) {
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
    return drawnMeshes;
}

std::vector<core::DMat4> ModelViewer::PreparePose(const nexum::assets::Model& model) {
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
    return reference;
}

void ModelViewer::ReportShown(const nexum::assets::LoadedModel& loaded) {
    const nexum::assets::Model& model = loaded.model;
    const double milliseconds = m_loadingClock.Elapsed().count() * kMillisecondsPerSecond;
    m_log->Info(kViewerCategory,
                "loaded the model " + m_name + " in " + std::to_string(std::lround(milliseconds)) +
                    " ms: " + std::to_string(m_meshes.size()) + " of " + std::to_string(model.meshes.size()) +
                    " meshes drawn, " + std::to_string(loaded.textures.size()) + " textures, " +
                    std::to_string(model.clips.size()) + " clips");
    if (!m_drawable) {
        m_log->Warning(kViewerCategory, "no clip of the model " + m_name + " has keys, so it is not drawn");
        return;
    }
    // The knowledge center: no real file has a clip without keys, and the original would close when drawing
    // it (its spec of the animations, section 7.1). The viewer lists it, and it shows the reference pose.
    std::vector<std::string> keyless;
    for (std::size_t clip = 0; clip < model.clips.size(); ++clip) {
        if (model.clips[clip].keyCount == 0) {
            keyless.push_back(std::to_string(clip + 1));
        }
    }
    if (!keyless.empty()) {
        const bool one = keyless.size() == 1;
        m_log->Warning(kViewerCategory,
                       "of the " + std::to_string(model.clips.size()) + " clips of the model " + m_name +
                           (one ? ", the clip " : ", the clips ") + JoinNames(keyless) +
                           (one ? " has no keys: the original would close when drawing it"
                                : " have no keys: the original would close when drawing them") +
                           ", so the viewer shows the reference pose");
    }
}

void ModelViewer::StartClip(std::size_t clip) noexcept {
    m_clip = clip;
    m_cursor = {};
    m_cursorBefore = {};
    m_lastTickSpeed = 0.0F;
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
    if (const std::optional<render::ClipRect> area = CutToTarget(m_sceneArea, target)) {
        m_scene.SetViewProjection(m_camera->ViewProjection(target, *area));
    } else {
        const float aspect = target.width == 0 || target.height == 0
                                 ? 1.0F
                                 : static_cast<float>(target.width) / static_cast<float>(target.height);
        m_scene.SetViewProjection(m_camera->ViewProjection(aspect));
    }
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
        ChooseNextClip(true);
        return ViewerAnswer::Continue;
    case Key::Left:
        ChooseNextClip(false);
        return ViewerAnswer::Continue;
    case Key::Equals:
    case Key::KeypadPlus:
        SetSpeedSteps(m_speedSteps + 1);
        return ViewerAnswer::Continue;
    case Key::Minus:
    case Key::KeypadMinus:
        SetSpeedSteps(m_speedSteps == 0 ? 0 : m_speedSteps - 1);
        return ViewerAnswer::Continue;
    case Key::Period:
        StepOneTick();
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
        SetPaused(!m_paused);
        break;
    case Key::E:
        SetEnd(m_end == animation::ClipEnd::Repeat ? animation::ClipEnd::StopAtEnd
                                                   : animation::ClipEnd::Repeat);
        break;
    case Key::L:
        SetLightOn(!m_lighting.lightOn);
        break;
    case Key::Home:
        ResetCamera();
        break;
    default:
        break;
    }
    return ViewerAnswer::Continue;
}

void ModelViewer::ChooseNextClip(bool forward) noexcept {
    if (!m_model || m_model->model.clips.empty()) {
        return;
    }
    const std::size_t count = m_model->model.clips.size();
    ChooseClip(forward ? (m_clip + 1) % count : (m_clip + count - 1) % count);
}

void ModelViewer::ChooseClip(std::size_t clip) noexcept {
    if (!m_model || clip >= m_model->model.clips.size()) {
        return;
    }
    // The new clip starts at key 0, without blending with the one before (TD-0054).
    StartClip(clip);
    m_stepAsked = false;
}

void ModelViewer::SetPaused(bool paused) noexcept {
    m_paused = paused;
    m_stepAsked = false;
}

void ModelViewer::StepOneTick() noexcept {
    m_stepAsked = m_paused;
}

void ModelViewer::SetSpeedSteps(std::uint32_t steps) noexcept {
    m_speedSteps = std::min(steps, kMostSpeedSteps);
}

void ModelViewer::SetEnd(animation::ClipEnd end) noexcept {
    m_end = end;
}

void ModelViewer::SetLightOn(bool on) noexcept {
    m_lighting.lightOn = on;
}

void ModelViewer::ResetCamera() noexcept {
    if (m_camera) {
        m_camera->Reset();
    }
}

} // namespace mu::viewer
