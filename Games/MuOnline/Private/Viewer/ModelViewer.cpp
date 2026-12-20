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
#include "Mu/Viewer/CharacterFigure.hpp"
#include "Mu/Viewer/MonsterFigure.hpp"
#include "Nexum/Animation/DisplayedPose.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/PartFit.hpp"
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

// "1 part", "5 parts".
[[nodiscard]] std::string PartsOf(std::size_t count) {
    return std::to_string(count) + (count == 1 ? " part" : " parts");
}

// The states of a figure, with their texts kept by the viewer.
[[nodiscard]] std::vector<StateOfFigure> KeepStates(const characters::FigureStates& figure) {
    std::vector<StateOfFigure> states;
    states.reserve(figure.States().size());
    for (const characters::FigureState& state : figure.States()) {
        states.push_back(StateOfFigure{.name = std::string(state.name),
                                       .action = state.action,
                                       .timing = state.timing,
                                       .bonus = state.bonus,
                                       .actionSource = std::string(state.actionSource),
                                       .speedSource = std::string(state.speedSource)});
    }
    return states;
}

// The models of the figure `models` whose meshes are drawn: those after the first, which only gives the pose,
// when `partsOverPose`, and the first alone otherwise. `models` has at least one model.
[[nodiscard]] std::span<const nexum::assets::LoadedModel>
DrawnOf(std::span<const nexum::assets::LoadedModel> models, bool partsOverPose) noexcept {
    return partsOverPose ? models.subspan(1) : models.first(1);
}

// The fastest speed chosen by hand.
constexpr float kMostSpeed = static_cast<float>(kMostSpeedSteps) * kSpeedStep;
// How far, in steps, a speed may miss a step of kSpeedStep and still be on it: a speed made of steps, as
// SetSpeedSteps gives it, may miss its step by the rounding of a float.
constexpr float kOnStep = 0.001F;

// The steps of the first speed of kSpeedStep above `speed`, at most kMostSpeedSteps.
[[nodiscard]] std::uint32_t StepsAbove(float speed) noexcept {
    const float steps = std::floor((speed / kSpeedStep) + kOnStep) + 1.0F;
    return steps >= static_cast<float>(kMostSpeedSteps) ? kMostSpeedSteps : static_cast<std::uint32_t>(steps);
}

// The steps of the first speed of kSpeedStep below `speed`, from 0 to kMostSpeedSteps.
[[nodiscard]] std::uint32_t StepsBelow(float speed) noexcept {
    const float steps = std::ceil((speed / kSpeedStep) - kOnStep) - 1.0F;
    if (steps <= 0.0F) {
        return 0;
    }
    return steps >= static_cast<float>(kMostSpeedSteps) ? kMostSpeedSteps : static_cast<std::uint32_t>(steps);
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

// Widens the box to hold the meshes drawn of the model, placed in the reference pose, which the camera
// frames.
void HoldMeshes(ModelBounds& bounds, bool& first, const nexum::assets::Model& model,
                std::span<const std::size_t> drawnMeshes, std::span<const core::DMat4> reference) {
    for (const std::size_t index : drawnMeshes) {
        for (const nexum::assets::ModelVertex& vertex : model.meshes[index].vertices) {
            Hold(bounds, first, core::Vec3(animation::PlacedPosition(reference, vertex)));
        }
    }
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
    : m_jobs(&jobs), m_textureFolders(std::move(textureFolders)), m_log(&log), m_opening(loader, log),
      m_reportTimer(now, kReportPeriod), m_scene(kBackground) {}

ModelViewer::~ModelViewer() = default;

core::Result<void> ModelViewer::Open(std::string_view name) {
    // A loose model is a figure of one model, its textures looked for in the folders of the viewer, or in its
    // own folder.
    FigureRequest figure{.name = std::string(name), .models = {}, .kind = FigureKind::Model};
    figure.models.push_back(FigureModel{.name = std::string(name), .textureFolders = m_textureFolders});
    return OpenFigure(std::move(figure), FigureLook{});
}

core::Result<void> ModelViewer::OpenCharacter(const characters::CharactersData& data,
                                              std::size_t characterClass, std::size_t form) {
    auto figure = CharacterFigure(data, characterClass, form);
    if (!figure) {
        return tl::unexpected(figure.error());
    }
    // The class and the form are in the data, which CharacterFigure checked.
    const characters::FigureStates states = characters::ClassStates(data, characterClass);
    return OpenFigure(std::move(*figure), FigureLook{.partsOverPose = true,
                                                     .meshes = {},
                                                     .light = FigureLight::OwnPlayer,
                                                     .hairPulses = data.classes[characterClass].hairPulse,
                                                     .monsterLighting = {},
                                                     .states = KeepStates(states),
                                                     .source = data.classes[characterClass].source});
}

core::Result<void> ModelViewer::OpenMonster(const characters::CharactersData& data, std::size_t monster) {
    auto figure = MonsterFigure(data, monster);
    if (!figure) {
        return tl::unexpected(figure.error());
    }
    // The monster is in the data, which MonsterFigure checked.
    const characters::FigureStates states = characters::MonsterStates(data, monster);
    return OpenFigure(std::move(figure->figure), FigureLook{.partsOverPose = figure->body,
                                                            .meshes = figure->meshes,
                                                            .light = FigureLight::Monster,
                                                            .hairPulses = false,
                                                            .monsterLighting = figure->lighting,
                                                            .states = KeepStates(states),
                                                            .source = data.monsters[monster].source});
}

core::Result<void> ModelViewer::OpenFigure(FigureRequest figure, FigureLook look) {
    if (auto opened = m_opening.Open(std::move(figure)); !opened) {
        return opened;
    }
    m_look = std::move(look);
    ForgetShown();
    return {};
}

void ModelViewer::ForgetShown() noexcept {
    m_meshes.clear();
    m_meshStates.clear();
    m_skeleton.reset();
    m_camera.reset();
    m_drawable = false;
    m_state.reset();
    // The scene of the last frame may still name the meshes given back.
    m_scene.Reset(kBackground);
}

std::span<const nexum::assets::ModelClip> ModelViewer::Clips() const noexcept {
    const nexum::assets::LoadedModel* shown = Shown();
    if (shown == nullptr) {
        return {};
    }
    return shown->model.clips;
}

std::span<const assets::MeshState> ModelViewer::MeshStates() const noexcept {
    if (Shown() == nullptr) {
        return {};
    }
    return m_meshStates;
}

std::span<const nexum::assets::LoadedModel> ModelViewer::DrawnModels() const noexcept {
    if (Shown() == nullptr) {
        return {};
    }
    // The figure shown is the one asked last, which m_look describes.
    return DrawnOf(m_opening.Models(), m_look.partsOverPose);
}

std::string_view ModelViewer::FigureSource() const noexcept {
    if (Shown() == nullptr) {
        return {};
    }
    return m_look.source;
}

std::span<const StateOfFigure> ModelViewer::States() const noexcept {
    if (Shown() == nullptr) {
        return {};
    }
    return m_look.states;
}

bool ModelViewer::CanPlay(std::size_t state) const noexcept {
    const std::span<const StateOfFigure> states = States();
    return state < states.size() && states[state].action < Clips().size();
}

const StateOfFigure* ModelViewer::PlayingState() const noexcept {
    // The state that plays is one of the figure shown: Show chooses it, and ForgetShown forgets it.
    return m_state ? &m_look.states[*m_state] : nullptr;
}

float ModelViewer::Speed() const noexcept {
    if (const StateOfFigure* playing = PlayingState(); playing != nullptr && !m_speedByHand) {
        return playing->timing.speed;
    }
    return static_cast<float>(m_speedSteps) * kSpeedStep;
}

animation::ClipEnd ModelViewer::End() const noexcept {
    if (const StateOfFigure* playing = PlayingState(); playing != nullptr && !m_endByHand) {
        return playing->timing.end;
    }
    return m_end;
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
    MoveOpeningOn();
    // 5. Fixed ticks.
    RunTicks(frameTime);
    // 6. Drawing, which only reads.
    return Draw(target);
}

void ModelViewer::MoveOpeningOn() {
    if (!m_opening.MoveOn()) {
        return;
    }
    if (auto shown = Show(m_opening.Models()); !shown) {
        ForgetShown();
        m_opening.Refuse(std::move(shown.error().message));
    }
}

core::Result<void> ModelViewer::Show(std::span<const nexum::assets::LoadedModel> models) {
    const bool partsOverPose = m_look.partsOverPose;
    const nexum::assets::LoadedModel& posed = models.front();
    // A loose model and a monster model draw their own meshes with their own pose; a character and a body,
    // the meshes of their parts with the pose of the model of the player, so each part must fit that
    // skeleton.
    const std::span<const nexum::assets::LoadedModel> drawn = DrawnOf(models, partsOverPose);
    if (partsOverPose) {
        for (const nexum::assets::LoadedModel& part : drawn) {
            if (auto fits =
                    animation::CheckPartFits(assets::ModelNameOf(part.name), part.model, posed.model.bones);
                !fits) {
                return fits;
            }
        }
    }
    m_meshes.clear();
    m_meshStates.clear();
    std::vector<std::vector<std::size_t>> drawnMeshes;
    drawnMeshes.reserve(drawn.size());
    const bool loose = m_opening.Kind() == FigureKind::Model;
    for (const nexum::assets::LoadedModel& model : drawn) {
        // The textures of a loose model are named by the name Open took, as in slice 5; those of the other
        // figures, by the name of their model, since the figure is named by its form or by its monster.
        const std::string name(loose ? m_opening.Name() : assets::ModelNameOf(model.name));
        drawnMeshes.push_back(KeepDrawnMeshes(model, name));
    }
    if (m_meshes.size() > render::SceneList::kMaxDraws) {
        return core::MakeError(
            NamedFigure(m_opening.Kind(), m_opening.Name()) + " has " + std::to_string(m_meshes.size()) +
            " meshes to draw, but a scene holds at most " + std::to_string(render::SceneList::kMaxDraws));
    }
    const std::vector<core::DMat4> reference = PreparePose(posed.model);
    ModelBounds bounds;
    bool first = true;
    for (std::size_t model = 0; model < drawn.size(); ++model) {
        HoldMeshes(bounds, first, drawn[model].model, drawnMeshes[model], reference);
    }
    m_camera.emplace(bounds);
    ReportShown(posed, drawn);
    // A figure with states starts in its first, the idle; a loose model, and a figure whose model has no clip
    // for its idle, at the first clip.
    if (CanPlay(0)) {
        PlayState(0);
    } else {
        StartClip(0);
        m_state.reset();
    }
    return {};
}

std::vector<std::size_t> ModelViewer::KeepDrawnMeshes(const nexum::assets::LoadedModel& loaded,
                                                      const std::string& name) {
    const nexum::assets::Model& model = loaded.model;
    std::vector<bool> warned(model.materials.size(), false);
    std::vector<std::size_t> drawnMeshes;
    m_meshStates.reserve(m_meshStates.size() + model.meshes.size());
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        const std::uint16_t materialIndex = model.meshes[index].material;
        const nexum::assets::ModelMaterial& material = model.materials[materialIndex];
        const nexum::assets::MaterialTexture& texture = loaded.materials[materialIndex];
        // Only a monster model has meshes hidden or glowing by its data: a loose model has no data, and no
        // part of the body of a character has a hidden mesh (the knowledge center, its spec of the
        // animations, section 9), so the other figures have none.
        const assets::MeshState state = assets::StateOfMesh(
            assets::MeshOfModel{
                .index = index,
                .texture = materialIndex,
                .tags = material.tags,
                .file = assets::MeshTexture{.hasAlpha = texture.hasAlpha, .hasHoles = texture.hasHoles}},
            m_lighting.alpha, m_look.meshes);
        m_meshStates.push_back(state);
        // A mesh without vertices or triangles has nothing to draw, and was not sent.
        if (loaded.meshes[index] == render::MeshHandle{} || state == assets::MeshState::LeftOut) {
            continue;
        }
        if (!warned[materialIndex]) {
            WarnAboutMaterial(*m_log, name, material, texture);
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

void ModelViewer::ReportShown(const nexum::assets::LoadedModel& posed,
                              std::span<const nexum::assets::LoadedModel> drawn) {
    const nexum::assets::Model& model = posed.model;
    const bool partsOverPose = m_look.partsOverPose;
    const bool loose = m_opening.Kind() == FigureKind::Model;
    const std::string figure = NamedFigure(m_opening.Kind(), m_opening.Name());
    // The model whose clips play: the loose model, by the name Open took, the monster model, or the model of
    // the player.
    const std::string name(loose ? m_opening.Name() : assets::ModelNameOf(posed.name));
    std::size_t meshes = 0;
    for (const nexum::assets::LoadedModel& loaded : drawn) {
        meshes += loaded.model.meshes.size();
    }
    std::size_t textures = 0;
    for (const nexum::assets::LoadedModel& loaded : m_opening.Models()) {
        textures += loaded.textures.size();
    }
    const double milliseconds = m_opening.LoadingTime().count() * kMillisecondsPerSecond;
    const std::string counts =
        std::to_string(m_meshes.size()) + " of " + std::to_string(meshes) +
        (partsOverPose ? " meshes of its " + PartsOf(drawn.size()) + " drawn, " : " meshes drawn, ") +
        std::to_string(textures) + " textures, " + std::to_string(model.clips.size()) + " clips" +
        (loose ? "" : " of the model " + name);
    m_log->Info(kViewerCategory,
                "loaded " + figure + " in " + std::to_string(std::lround(milliseconds)) + " ms: " + counts);
    for (const StateOfFigure& state : m_look.states) {
        if (state.action >= model.clips.size()) {
            m_log->Warning(kViewerCategory, "the model " + name + " has no clip for the state " + state.name +
                                                " (action " + std::to_string(state.action) +
                                                "), so the viewer cannot play it");
        }
    }
    if (!m_drawable) {
        m_log->Warning(kViewerCategory, "no clip of the model " + name + " has keys, so " +
                                            (loose ? std::string("it") : figure) + " is not drawn");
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
                       "of the " + std::to_string(model.clips.size()) + " clips of the model " + name +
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

void ModelViewer::PlayState(std::size_t state) noexcept {
    StartClip(m_look.states[state].action);
    m_state = state;
    m_speedByHand = false;
    m_endByHand = false;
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
        const nexum::assets::LoadedModel* shown = Shown();
        if (shown != nullptr && m_drawable && (!m_paused || m_stepAsked)) {
            m_stepAsked = false;
            const float speed = Speed();
            animation::AdvanceCursor(m_cursor, speed, Timing(shown->model.clips[m_clip]));
            m_lastTickSpeed = speed;
        }
        m_diagnostics.RecordTickTime(m_tickStopwatch.Elapsed() - started);
    }
    m_diagnostics.RecordFrame(frameTime, frame);
}

animation::ClipTiming ModelViewer::Timing(const nexum::assets::ModelClip& clip) const noexcept {
    return animation::ClipTiming{.keyCount = clip.keyCount,
                                 .lockRootXY = clip.lockRootXY,
                                 .end = End(),
                                 .endNotice = 0.0F,
                                 .rules = assets::kModelClipRules};
}

core::Result<void> ModelViewer::Draw(render::TargetSize target) {
    NEXUM_PROFILE_SCOPE("draw");
    m_scene.Reset(kBackground);
    const nexum::assets::LoadedModel* shown = Shown();
    if (shown == nullptr || !m_skeleton || !m_camera || !m_drawable) {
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
    // The pose of the first model of the figure is the bones of the scene, and every mesh drawn starts at
    // them.
    const auto firstBone = AddPose(*m_skeleton, shown->model.clips[m_clip]);
    if (!firstBone) {
        return tl::unexpected(firstBone.error());
    }
    const assets::ModelLighting lighting = LightingOfFrame();
    for (const DrawnMesh& drawn : m_meshes) {
        const assets::MeshDrawing drawing = assets::DrawingOfMesh(drawn.state, lighting);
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

assets::ModelLighting ModelViewer::LightingOfFrame() const noexcept {
    assets::ModelLighting lighting = m_lighting;
    switch (m_look.light) {
    case FigureLight::LooseModel:
        return m_lighting;
    case FigureLight::OwnPlayer:
        // The pulse moves between two ticks, so it is worked out for the frame drawn.
        lighting =
            assets::ViewerCharacterLighting(m_look.hairPulses, m_ticks.ElapsedTicks(), m_ticks.Alpha());
        break;
    case FigureLight::Monster:
        lighting = m_look.monsterLighting;
        break;
    }
    lighting.lightOn = m_lighting.lightOn;
    return lighting;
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
    case Key::Left:
        if (States().empty()) {
            ChooseNextClip(key == Key::Right);
        } else {
            ChooseNextState(key == Key::Right);
        }
        return ViewerAnswer::Continue;
    case Key::Equals:
    case Key::KeypadPlus:
        SpeedUp();
        return ViewerAnswer::Continue;
    case Key::Minus:
    case Key::KeypadMinus:
        SlowDown();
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
        SetEnd(End() == animation::ClipEnd::Repeat ? animation::ClipEnd::StopAtEnd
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
    const std::size_t count = Clips().size();
    if (count == 0) {
        return;
    }
    ChooseClip(forward ? (m_clip + 1) % count : (m_clip + count - 1) % count);
}

void ModelViewer::ChooseNextState(bool forward) noexcept {
    const std::size_t count = States().size();
    const std::size_t from = m_state.value_or(forward ? count - 1 : 0);
    for (std::size_t step = 1; step <= count; ++step) {
        const std::size_t state = forward ? (from + step) % count : (from + count - step) % count;
        if (CanPlay(state)) {
            ChooseState(state);
            return;
        }
    }
}

void ModelViewer::ChooseClip(std::size_t clip) noexcept {
    if (clip >= Clips().size()) {
        return;
    }
    // The new clip starts at key 0, without blending with the one before (TD-0054).
    StartClip(clip);
    m_state.reset();
    m_stepAsked = false;
}

void ModelViewer::ChooseState(std::size_t state) noexcept {
    if (!CanPlay(state)) {
        return;
    }
    // The new clip starts at key 0, without blending with the one before (TD-0054).
    PlayState(state);
    m_stepAsked = false;
}

void ModelViewer::BackToGame() noexcept {
    m_speedByHand = false;
    m_endByHand = false;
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
    m_speedByHand = true;
}

void ModelViewer::SpeedUp() noexcept {
    if (const float speed = Speed(); speed < kMostSpeed) {
        SetSpeedSteps(StepsAbove(speed));
    }
}

void ModelViewer::SlowDown() noexcept {
    if (const float speed = Speed(); speed > 0.0F) {
        SetSpeedSteps(StepsBelow(speed));
    }
}

void ModelViewer::SetEnd(animation::ClipEnd end) noexcept {
    m_end = end;
    m_endByHand = true;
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
