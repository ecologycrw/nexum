#include "Mu/MapTool/MapTools.hpp"

#include <memory>
#include <utility>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundScene.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/MapTool/CellInspector.hpp"
#include "Mu/MapTool/MapArrangement.hpp"
#include "Mu/MapTool/ObjectInspector.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Platform/Input.hpp"

namespace mu::maptool {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
namespace platform = nexum::platform;

namespace {

// The arrangement, the kinds and the panels of the tool are fixed, so the shell refuses one only when the
// code is wrong.
template <typename Value>
[[nodiscard]] Value Accepted(core::Result<Value> made) {
    NEXUM_ASSERT(made.has_value());
    return std::move(*made);
}

// Gives the panel, which the shell owns from then on.
template <typename Panel>
const Panel* AddPanel(authoring::ToolShell& shell, std::unique_ptr<Panel> panel) {
    const Panel* const added = panel.get();
    const core::Result<void> taken = shell.AddPanel(Panel::kEntry, std::move(panel));
    NEXUM_ASSERT(taken.has_value());
    return added;
}

// Adds the two kinds of choice to the shell, the first of which brings the Inspector.
[[nodiscard]] MapChoice AddKinds(authoring::ToolShell& shell, const MapOpening& opening,
                                 const ObjectPlaces& places,
                                 const core::Result<characters::CharactersData>& characters) {
    const authoring::SelectionKind cellKind =
        Accepted(shell.AddSelectionKind(kCellKindTitle, std::make_unique<CellInspector>(opening)));
    const authoring::SelectionKind objectKind = Accepted(
        shell.AddSelectionKind(kObjectKindTitle, std::make_unique<ObjectInspector>(places, characters)));
    return MapChoice(shell.Choice(), cellKind, objectKind);
}

} // namespace

MapTools::MapTools(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                   const SessionInView& session, const core::Result<characters::CharactersData>& characters,
                   const ToolsOnGpu& gpu, nexum::debug::Logger& log)
    : m_textures(gpu.textures), m_hasSession(session.server != nullptr), m_list(jobs, cache, log),
      m_opening(jobs, cache, log), m_groundView(gpu.start), m_places(*session.world, session.client),
      m_session(m_places, m_opening, m_view), m_orders(session.client, m_session),
      m_shell(Accepted(authoring::ToolShell::Create(log, kMapToolArrangement))),
      m_choice(AddKinds(m_shell, m_opening, m_places, characters)) {
    const SessionOnMap shown{.map = &m_session, .client = session.client, .orders = &m_orders};
    if (gpu.grounds != nullptr) {
        m_ground.emplace(jobs, cache, *gpu.grounds, log);
        // Before the panel Map, so its tab comes first.
        m_groundPanel = AddPanel(
            m_shell, std::make_unique<GroundPanel>(*m_ground, m_opening, m_groundView, shown, m_choice));
        m_shell.BringToFront(GroundPanel::kEntry.name);
    }
    m_map =
        AddPanel(m_shell, std::make_unique<MapPanel>(m_opening, m_view, shown, m_choice, *gpu.textures, log));
    m_maps = AddPanel(m_shell, std::make_unique<MapsPanel>(m_list, m_opening));
    m_layers =
        AddPanel(m_shell, std::make_unique<LayersPanel>(m_opening, m_view, m_ground ? &*m_ground : nullptr));
    m_around =
        AddPanel(m_shell, std::make_unique<AroundPanel>(session.server, m_session, m_choice, characters));
}

MapTools::~MapTools() {
    m_shell.ReleaseTextures(*m_textures);
}

MapToolAnswer MapTools::OnEvent(const platform::Event& event) noexcept {
    const bool ours = m_shell.OnEvent(event) == authoring::EventUse::Program;
    const bool escape = event.kind == platform::EventKind::KeyPressed && event.key == platform::Key::Escape;
    return ours && escape ? MapToolAnswer::Close : MapToolAnswer::Continue;
}

core::Result<void> MapTools::Frame(platform::PixelSize target, nexum::time::Seconds sincePrevious,
                                   float alpha) {
    m_places.SetAlpha(alpha);
    m_groundView.StartFrame({.width = target.width, .height = target.height}, alpha);
    OpenFirstMap();
    m_session.FollowWorld();
    m_choice.DropGone(m_opening.Asked(), m_session.World());
    OpenGround();
    m_framedOpening = m_opening.Asked().state == AskedMapState::Open ? m_opening.Asked().opening : 0;
    m_shell.BeginFrame(target, sincePrevious);
    m_shell.DrawTools();
    core::Result<void> drawn = m_shell.EndFrame(*m_textures, m_overlay);
    m_framed = drawn.has_value();
    // A panel may have asked for another map.
    OpenGround();
    return drawn;
}

void MapTools::SendGround() {
    if (m_ground) {
        m_ground->Step();
    }
}

void MapTools::FillScene(nexum::render::SceneList& scene, nexum::time::Seconds sinceStart) const {
    scene.Reset(ground::kBackground);
    const std::optional<GroundSight>& sight = m_groundView.Sight();
    if (const ground::LoadedGround* const loaded = ReadyGround(); loaded != nullptr && sight) {
        ground::ShowGround(*loaded, sight->viewProjection, ground::WaterMovementAt(sinceStart), scene);
    }
}

bool MapTools::ShowsGround() const noexcept {
    return ReadyGround() != nullptr && m_groundView.Sight();
}

const ground::LoadedGround* MapTools::ReadyGround() const noexcept {
    const ground::AskedGround* const asked = Ground();
    return asked != nullptr && asked->ground ? &*asked->ground : nullptr;
}

const ground::AskedGround* MapTools::Ground() const noexcept {
    return m_ground ? &m_ground->Asked() : nullptr;
}

const AskedMap* MapTools::ShownMap() const noexcept {
    const AskedMap& asked = m_opening.Asked();
    const std::uint64_t shown =
        m_shell.IsPanelSeen(MapPanel::kEntry.name) ? m_map->DrawnOpening() : m_framedOpening;
    return m_framed && asked.opening != 0 && shown == asked.opening ? &asked : nullptr;
}

void MapTools::ChooseCell(nexum::gridrpg::GridCell cell) noexcept {
    const AskedMap& asked = m_opening.Asked();
    if (asked.grid && asked.grid->At(cell)) {
        m_choice.ChooseCell(asked.opening, cell);
    }
}

void MapTools::OpenFirstMap() {
    const bool wanted = !m_hasSession && m_opening.Asked().state == AskedMapState::None;
    if (wanted && m_list.State() == MapListState::Listed) {
        m_opening.Open(m_list.Maps().front());
    }
}

void MapTools::OpenGround() {
    if (!m_ground || m_groundRequest == m_opening.Requests()) {
        return;
    }
    m_groundRequest = m_opening.Requests();
    m_ground->Open(m_opening.Asked().numbers);
    // The ground that was already there stays, with the camera where it was.
    if (!m_ground->Asked().ground) {
        m_groundView.StartAgain();
    }
}

} // namespace mu::maptool
