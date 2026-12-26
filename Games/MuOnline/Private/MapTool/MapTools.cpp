#include "Mu/MapTool/MapTools.hpp"

#include <memory>
#include <utility>

#include "Mu/MapTool/CellInspector.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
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
                   nexum::render::TextureStore& textures, nexum::debug::Logger& log)
    : m_textures(&textures), m_hasSession(session.server != nullptr), m_list(jobs, cache, log),
      m_opening(jobs, cache, log), m_places(*session.world, session.client),
      m_session(m_places, m_opening, m_view),
      m_shell(Accepted(authoring::ToolShell::Create(log, kMapToolArrangement))),
      m_choice(AddKinds(m_shell, m_opening, m_places, characters)) {
    m_map = AddPanel(m_shell,
                     std::make_unique<MapPanel>(m_opening, m_view,
                                                SessionOnMap{.map = &m_session, .client = session.client},
                                                m_choice, textures, log));
    m_maps = AddPanel(m_shell, std::make_unique<MapsPanel>(m_list, m_opening));
    AddPanel(m_shell, std::make_unique<LayersPanel>(m_opening, m_view));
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
    OpenFirstMap();
    m_session.FollowWorld();
    m_choice.DropGone(m_opening.Asked(), m_session.World());
    m_shell.BeginFrame(target, sincePrevious);
    m_shell.DrawTools();
    core::Result<void> drawn = m_shell.EndFrame(*m_textures, m_overlay);
    m_framed = drawn.has_value();
    return drawn;
}

const AskedMap* MapTools::ShownMap() const noexcept {
    const AskedMap& asked = m_opening.Asked();
    const bool shown = m_framed && asked.opening != 0 && m_map->DrawnOpening() == asked.opening;
    return shown ? &asked : nullptr;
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

} // namespace mu::maptool
