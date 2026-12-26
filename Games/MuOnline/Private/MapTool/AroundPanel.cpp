#include "Mu/MapTool/AroundPanel.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <tuple>

#include "MarkDrawing.hpp"
#include "Mu/CountText.hpp"
#include "Mu/ItemMiddle.hpp"
#include "Mu/MapTool/ObjectNames.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::debug::LogLine;
using nexum::gridrpg::GridCell;
using world::WorldObject;

namespace {

// The name, the cell and how far the object is.
constexpr int kColumns = 3;
// The widest cell that the server may say, which the column of the cells has room for.
constexpr const char* kWidestCell = "255, 255";
constexpr const char* kStepsTitle = "Passos";

void DrawText(std::string_view text) {
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

} // namespace

int StepsBetween(GridCell one, GridCell other) noexcept {
    return std::max(std::abs(one.x - other.x), std::abs(one.y - other.y));
}

AroundPanel::AroundPanel(const online::ServerAdapter* server, SessionMap& session, const MapChoice& choice,
                         const nexum::core::Result<characters::CharactersData>& characters)
    : m_server(server), m_session(&session), m_choice(choice), m_characters(&characters) {
    m_objects.reserve(ObjectMarks::kMost);
}

void AroundPanel::Draw() {
    m_lines.clear();
    m_heroLine.reset();
    m_followKey.reset();
    DrawSession();
    const world::WorldView& world = m_session->World();
    const world::Hero& hero = world.HeroState();
    if (!hero.loaded && world.Objects().empty()) {
        return;
    }
    if (hero.loaded) {
        DrawHero(hero);
    }
    ListObjects();
    ImGui::Text("%zu %s em volta", m_objects.size(), NameOfCount(m_objects.size(), "objeto", "objetos"));
    if (!m_objects.empty()) {
        ImGui::TextWrapped("Passos até o personagem, com a diagonal valendo um.");
        DrawObjects();
    }
}

void AroundPanel::DrawSession() const {
    if (m_server == nullptr) {
        ImGui::TextWrapped("Sem uma sessão, não há ninguém em volta.");
        return;
    }
    const online::ServerStatus status = m_server->Status();
    switch (status.state) {
    case online::ServerState::Connecting:
        ImGui::TextUnformatted("Sessão: entrando no mundo...");
        break;
    case online::ServerState::InWorld:
        ImGui::TextUnformatted("Sessão: no mundo");
        break;
    case online::ServerState::Ended:
        ImGui::TextUnformatted("Sessão: terminou");
        break;
    case online::ServerState::Failed:
        ImGui::TextWrapped("Sessão: falhou: %.*s", static_cast<int>(status.reason.size()),
                           status.reason.data());
        break;
    }
}

void AroundPanel::DrawHero(const world::Hero& hero) {
    const world::WorldView& world = m_session->World();
    const std::optional<ObjectPlace> place = m_session->Places().PlaceOf(hero.id);
    // Where it goes is in the title, so no line of the panel moves when it starts or ends a walk.
    if (place && place->goal) {
        ImGui::Text("Seu personagem, indo à (%d, %d):", place->goal->x, place->goal->y);
    } else {
        ImGui::TextUnformatted("Seu personagem:");
    }
    const WorldObject* const object = world.Find(hero.id);
    LogLine line;
    if (object != nullptr) {
        AppendObjectName(line, *object, *m_characters);
    } else {
        line.Append("ainda fora da visão");
    }
    if (place) {
        line.Append(" (").AppendNumber(static_cast<std::uint64_t>(place->cell.x)).Append(", ");
        line.AppendNumber(static_cast<std::uint64_t>(place->cell.y)).Append(")");
    }
    m_heroLine = DrawnLine{.id = hero.id, .middle = DrawLine(hero.id, MarkKind::Hero, line.View())};
    bool follows = m_session->FollowsHero();
    if (ImGui::Checkbox("Seguir o personagem", &follows)) {
        m_session->SetFollowsHero(follows);
    }
    m_followKey = LastItemMiddle();
    if (!m_session->ShowsObjects()) {
        ImGui::TextWrapped("O mapa aberto não é o do personagem, e as marcas não aparecem nele.");
    }
}

void AroundPanel::ListObjects() {
    const world::WorldView& world = m_session->World();
    const world::Hero& hero = world.HeroState();
    m_objects.clear();
    for (const WorldObject& object : world.Objects()) {
        if (!IsHero(hero, object.id)) {
            m_objects.push_back(&object);
        }
    }
    std::ranges::sort(m_objects, {}, [&hero](const WorldObject* object) {
        return std::tuple(MarkKindOf(*object, hero), object->id.value);
    });
}

void AroundPanel::DrawObjects() {
    // The arrangement keeps the windows, and not the columns of a table.
    if (!ImGui::BeginTable("objects", kColumns,
                           ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit |
                               ImGuiTableFlags_NoSavedSettings)) {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Nome", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Célula", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize(kWidestCell).x);
    ImGui::TableSetupColumn(kStepsTitle, ImGuiTableColumnFlags_WidthFixed,
                            ImGui::CalcTextSize(kStepsTitle).x);
    ImGui::TableHeadersRow();
    // The clipper gives only the lines in sight. With the height of a line, it does not draw the first one to
    // measure it.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(std::min<std::size_t>(m_objects.size(), std::numeric_limits<int>::max())),
                  ImGui::GetTextLineHeight() + (2.0F * ImGui::GetStyle().CellPadding.y));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            DrawObject(*m_objects[static_cast<std::size_t>(line)]);
        }
    }
    ImGui::EndTable();
}

void AroundPanel::DrawObject(const WorldObject& object) {
    const ObjectPlaces& places = m_session->Places();
    const world::Hero& hero = places.World().HeroState();
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    LogLine name;
    AppendObjectName(name, object, *m_characters);
    m_lines.push_back(
        DrawnLine{.id = object.id, .middle = DrawLine(object.id, MarkKindOf(object, hero), name.View())});
    ImGui::TableNextColumn();
    const GridCell cell = places.PlaceOf(object).cell;
    ImGui::Text("%d, %d", static_cast<int>(cell.x), static_cast<int>(cell.y));
    ImGui::TableNextColumn();
    if (const std::optional<ObjectPlace> from = places.PlaceOf(hero.id)) {
        ImGui::Text("%d", StepsBetween(from->cell, cell));
    }
}

Vec2 AroundPanel::DrawLine(world::ObjectId id, MarkKind kind, std::string_view text) {
    ImGui::PushID(static_cast<int>(id.value));
    // The mark and the text are drawn over the line that takes the click, so a name from outside is never a
    // label of ImGui.
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable("##object", m_choice.Object() == id, ImGuiSelectableFlags_SpanAllColumns)) {
        Choose(id);
    }
    const Vec2 middle = LastItemMiddle();
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(corner);
    const float height = ImGui::GetTextLineHeight();
    const float radius = height / 2.0F;
    DrawMark(*ImGui::GetWindowDrawList(), Vec2{corner.x + radius, corner.y + radius}, kind, radius);
    ImGui::Dummy(ImVec2{height, height});
    ImGui::SameLine();
    DrawText(text);
    ImGui::PopID();
    return middle;
}

void AroundPanel::Choose(world::ObjectId id) {
    const world::WorldView& world = m_session->World();
    const bool inView = world.Find(id) != nullptr;
    if (inView) {
        m_choice.ChooseObject(id);
    }
    if (inView || IsHero(world.HeroState(), id)) {
        m_session->ShowObject(id);
    }
}

std::optional<Vec2> AroundPanel::LineMiddle(world::ObjectId id) const noexcept {
    if (m_heroLine && m_heroLine->id == id) {
        return m_heroLine->middle;
    }
    const auto line = std::ranges::find(m_lines, id, &DrawnLine::id);
    return line == m_lines.end() ? std::nullopt : std::optional(line->middle);
}

} // namespace mu::maptool
