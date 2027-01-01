#include "Mu/MapTool/MapPeople.hpp"

#include <cstddef>
#include <ranges>

#include "MarkDrawing.hpp"
#include "Mu/CountText.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::GridCell;

namespace {

// The way that the character still has, and the cell where the player sends it.
void DrawOrders(const MapPicture& picture, const HeroOrders& orders, ImDrawList& list) {
    DrawWay(list, picture, orders.Way());
    const std::optional<GridCell> target = orders.Target();
    if (const std::optional<Vec2> place = target ? picture.SeenAt(MiddlePointOf(*target)) : std::nullopt) {
        DrawTarget(list, *place);
    }
}

// A mark, with the two frames around the chosen one.
void DrawObject(const MapPicture& picture, const ObjectMark& mark, bool chosen, ImDrawList& list) {
    const std::optional<Vec2> place = picture.SeenAt(mark.middle);
    if (!place) {
        return;
    }
    const float radius = RadiusOf(mark.kind);
    // Under the mark and its short line, which goes over the frames.
    if (chosen) {
        DrawChosenFrames(list, *place - Vec2{radius, radius}, *place + Vec2{radius, radius});
    }
    if (const std::optional<Vec2> toward =
            mark.facing ? picture.StepSeenFrom(mark.middle, *mark.facing) : std::nullopt) {
        DrawFacing(list, *place, mark.kind, *toward);
    }
    DrawMark(list, *place, mark.kind, radius);
}

// Why a click does not have the character walk.
[[nodiscard]] const char* TextOf(WalkRefusal refusal) noexcept {
    switch (refusal) {
    case WalkRefusal::NoSession:
        return "O personagem não anda: não há uma sessão.";
    case WalkRefusal::NotInWorldYet:
        return "O personagem não anda: ele ainda não entrou no mundo.";
    case WalkRefusal::SessionOver:
        return "O personagem não anda: a sessão terminou.";
    case WalkRefusal::Replay:
        return "O personagem não anda com o clique num replay: ele repete a gravação.";
    case WalkRefusal::OtherMap:
        return "O personagem não anda: o mapa aberto não é o dele.";
    case WalkRefusal::NoGrid:
        return "O personagem não anda: falta a grade do mapa dele.";
    case WalkRefusal::OtherState:
        break;
    }
    return "O personagem não anda: o mapa aberto é outro estado do mapa dele.";
}

} // namespace

MapPeople::MapPeople(const SessionOnMap& session, const MapChoice& choice)
    : m_session(session), m_choice(choice) {}

void MapPeople::Follow(nexum::gridrpg::GridSize map) noexcept {
    if (m_session.map->ShowsObjects()) {
        m_marks.Follow(m_session.map->Places(), map);
    } else {
        m_marks.Clear();
    }
    m_session.orders->Follow(map);
}

void MapPeople::DrawNotices() const {
    if (const std::size_t outside = m_marks.OutsideTheMap(); outside > 0) {
        ImGui::TextWrapped("%zu %s fora deste mapa, sem marca.", outside,
                           NameOfCount(outside, "objeto", "objetos"));
    }
    if (const std::size_t past = m_marks.PastTheMost(); past > 0) {
        ImGui::TextWrapped("O mapa mostra até %zu marcas: %zu %s sem marca.", ObjectMarks::kMost, past,
                           NameOfCount(past, "objeto ficou", "objetos ficaram"));
    }
    DrawWalkNotices();
}

void MapPeople::DrawWalkNotices() const {
    if (const std::optional<WalkRefusal> refusal = m_session.orders->Refusal()) {
        ImGui::TextWrapped("%s", TextOf(*refusal));
    }
    const online::OnlineClient* const client = m_session.client;
    const rules::HeroWalk* const hero = client != nullptr ? client->WalkOfHero() : nullptr;
    if (hero == nullptr) {
        return;
    }
    if (const std::size_t corrections = client->CorrectionsOfHero(); corrections > 0) {
        ImGui::TextWrapped("O servidor corrigiu a posição do personagem %zu %s.", corrections,
                           NameOfCount(corrections, "vez", "vezes"));
    }
    if (const std::size_t unanswered = hero->Counts().unanswered; unanswered > 0) {
        ImGui::TextWrapped("O servidor não respondeu a %zu %s de andar.", unanswered,
                           NameOfCount(unanswered, "pedido", "pedidos"));
    }
}

void MapPeople::DrawOver(const MapPicture& picture) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    if (m_session.map->ShowsObjects()) {
        DrawOrders(picture, *m_session.orders, list);
    }
    // The first marks are drawn last, over the others.
    const std::optional<world::ObjectId> chosen = m_choice.Object();
    for (const ObjectMark& mark : std::views::reverse(m_marks.Marks())) {
        DrawObject(picture, mark, chosen == mark.id, list);
    }
}

void MapPeople::Click(MapButton button, const AskedMap& asked, const MapPicture& picture,
                      const ClickedPlace& at) {
    const std::optional<world::ObjectId> object = m_marks.At(at.place, picture);
    if (button == MapButton::Left) {
        Choose(asked, object, at.cell);
    } else {
        WalkTo(object, at.cell);
    }
}

void MapPeople::Choose(const AskedMap& asked, std::optional<world::ObjectId> object,
                       std::optional<GridCell> cell) {
    // The mark of the character may come before its object, which is then not there to be chosen.
    if (object && m_session.map->World().Find(*object) != nullptr) {
        m_choice.ChooseObject(*object);
        return;
    }
    if (cell && asked.grid) {
        m_choice.ChooseCell(asked.opening, *cell);
    }
}

void MapPeople::WalkTo(std::optional<world::ObjectId> object, std::optional<GridCell> cell) {
    // The mark of the character itself, which may cover many cells of a map seen from far, is no target.
    if (object && !IsHero(m_session.map->World().HeroState(), *object)) {
        if (const std::optional<ObjectPlace> there = m_session.map->Places().PlaceOf(*object)) {
            m_session.orders->WalkTo(there->cell);
        }
        return;
    }
    if (cell) {
        m_session.orders->WalkTo(*cell);
    }
}

} // namespace mu::maptool
